/**
 *  @file       <MURSER/solve/pt.cpp>
 *  @brief		PT solver, the method's main run.
 *  @date       September 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 40, 70, 150 }
#define HLOG_MODULE_NAME    "Solver-PT"
#include "solver.hpp"
using namespace MURSER;


static constexpr bool log_ = true;

#include <cmath> // for std::isfinite, on the warm-up's narrowed temperatures.
#include <thread>
#include <PTAPI/PT.hpp> // as of now PTAPI redefines symbols, so it can't be spread and have to remain in a single src.
#include <PTAPI/ExecTime.hpp>


// Empirical values...
// calibrated on M20_N150, 20 threads, in [us]. i5 13600KF.
static const uint64_t pt_construction_us       = 223018llu;
static const uint64_t pt_repair_us             = 46113llu; // single repair for a solution...
static const uint64_t pt_neighbor_us           = 100llu;
static const uint64_t pt_swap_us               = 1000llu;


/** Roughly how long PT takes, in [us]. */
uint64_t PT_Solver::estimate_execution_time(void) const noexcept
{


    const uint64_t replica_qtt  = parameters.pt.replica_count;
    const uint64_t thread_qtt   = std::min(replica_qtt, (uint64_t) execution_context.thread_qtt);
    const uint64_t busy_thread_factor = ((replica_qtt + thread_qtt - 1u) / thread_qtt); // accounting for the busiest thread.

    const uint64_t construction_time    = (pt_construction_us + pt_repair_us) * replica_qtt;
    const uint64_t search_time          = pt_neighbor_us * busy_thread_factor * (parameters.pt.swap_count * parameters.pt.markov_chain_length);
    const uint64_t overhead_time        = pt_swap_us * parameters.pt.swap_count;

    return construction_time + search_time + overhead_time;
}


MURSER::ExecutionStats MURSER::PT_Solver::solve(MURSER::Schedule & best_schedule)
{
    // the run's clock, warm-up included, since li2025's starts before its construction.
    PTAPI::ExecTime run_time;

    const uint64_t estimated_us = estimate_execution_time();
    const double estimated_sec  = ((double) estimated_us) / 1.0e6;
    murser_log(INFO, "Estimated PT time: " HLOG_FMT_NUMBER("%.02lf") " [s].", estimated_sec);


    // the warm-up, when successful, overrides the temperatures.
    float initial_temperature   = parameters.pt.initial_temperature;
    float final_temperature     = parameters.pt.final_temperature;

    bool warm_up_success        = false;
    uint64_t warm_up_elapsed_us = 0u;

    if (parameters.pt.warm_up) {
        const uint64_t warm_up_construction_us    = 0llu;
        const uint64_t warm_up_neighbor_us        = 57llu;

        // how many warm-up attempts give a positive transition. measured as well.
        const double warm_up_positive_ratio     = 0.87;

        const double warm_up_estimated_sec = parameters.pt.warm_up_parameters.estimate_time(execution_context.thread_qtt,
            warm_up_construction_us, warm_up_neighbor_us, warm_up_positive_ratio) / 1.0e6;
        murser_log(INFO, "Estimated warm-up time: " HLOG_FMT_NUMBER("%.02lf") " [s].", warm_up_estimated_sec);


        PTAPI::ExecTime warm_up_time;
        const MURSER::PT_WarmUpResult warm_up_result = MURSER::warm_up(problem, parameters.pt.warm_up_parameters, execution_context);

        warm_up_elapsed_us = warm_up_time.get_time_us();
        const double warm_up_elapsed_sec = ((double) warm_up_elapsed_us) / 1.0e6;
        murser_log(INFO, "Warm-up elapsed: " HLOG_FMT_NUMBER("%.02lf") " [s] (estimated: " HLOG_FMT_NUMBER("%.02lf") " [s], r. ratio: " HLOG_FMT_NUMBER("%+06.02lf") "%%),",
            warm_up_elapsed_sec, warm_up_estimated_sec, 1.0e2 * (warm_up_elapsed_sec / warm_up_estimated_sec - 1.0));

        // PTAPI takes floats, so the narrowing may underflow to 0 or overflow to inf.
        const float tempr_max = (float) warm_up_result.tempr_max;
        const bool fits_float = std::isfinite(tempr_max) && (tempr_max > 0.0f);

        warm_up_success = warm_up_result.success && fits_float;

        if (warm_up_success) {
            // only if unset.
            if (final_temperature < 0.0f) {
                final_temperature = tempr_max;
            }

        } else {
            const float default_final_temperature   = 2.0f;

            if (final_temperature < 0.0f) {
                final_temperature = default_final_temperature;
            }

            murser_log(WARNING, "Warm-up failed; temperatures: [" HLOG_FMT_DOUBLE ", " HLOG_FMT_DOUBLE "].",
                       (double) initial_temperature, (double) final_temperature);
        }

        if (final_temperature <= initial_temperature) {
            murser_log(WARNING, "Final temperature (" HLOG_FMT_DOUBLE ") isn't above the initial one (" HLOG_FMT_DOUBLE ").",
                         (double) final_temperature, (double) initial_temperature);
        }
    }


    // Assembling the PT solver.
    PTAPI::PT<MURSER::Schedule> the_method(
        initial_temperature,
        final_temperature,
        (int) parameters.pt.replica_count,
        (int) parameters.pt.markov_chain_length,
        (int) parameters.pt.swap_count,
        (int) parameters.pt.temperature_distribution,
        (int) parameters.pt.update_type,
        (int) parameters.pt.swaps_to_update_tempr
    );


    if (parameters.pt.set_ptl_stop_end) {
        // Parar o PT se não encontrar uma solução melhor após (0.1 * PTL)
        the_method.setPTLStopEnd(parameters.pt.ptl_stop_end_value);
    }


    if (parameters.pt.set_time_end) {
        // time limit [s]. if unset, li2025's TL = 10 m n / 1000.
        const MURSER_Instance & instance = problem.get_instance();
        const double time_end_sec = (parameters.pt.time_end_value > 0.0) ? parameters.pt.time_end_value
            : (10.0 * (double) instance.machine_qtt * (double) instance.job_qtt) / 1000.0;

        // the PT gets what the warm-up left.
        const double left_sec = time_end_sec - ((double) run_time.get_time_us()) / 1.0e6;
        murser_log(INFO, "PT time end: " HLOG_FMT_NUMBER("%.03lf") " [s] (left: " HLOG_FMT_NUMBER("%.03lf") " [s]).",
            time_end_sec, left_sec);

        // at least 1 ms, since 0 turns the limit off.
        the_method.setTimeEnd((int) std::max(1ll, std::llround(left_sec * 1000.0)));
    }


    // tracks the elapsed time...
    PTAPI::ExecTime exec_time;
    problem.start_clock();
    best_schedule = the_method.start((int) execution_context.thread_qtt, &problem);
    const uint64_t elapsed_us = exec_time.get_time_us();
    const uint64_t total_us   = run_time.get_time_us();

    const double elapsed_sec = ((double) elapsed_us) / 1.0e6;
    murser_log(INFO, "Elapsed: " HLOG_FMT_NUMBER("%.02lf") " [s] (estimated: " HLOG_FMT_NUMBER("%.02lf") " [s], r. ratio: " HLOG_FMT_NUMBER("%+06.02lf") "%%),",
        elapsed_sec, estimated_sec, 1.0e2 * (elapsed_sec / estimated_sec - 1.0));

    //int index = algo.getBestPTLSolIndex();


    return MURSER::ExecutionStats{
        .execution_id       = 0u,
        .problem            = problem,
        .parameters         = parameters,
        .context            = execution_context,
        .solution           = best_schedule,
        .instance           = problem.get_instance(),

        .execution_time_us  = total_us,
        .repair_count       = 0u, //problem.get_last_repair_count(), @TODO
        .pt                 = {
            .sol_index              = (uint32_t) the_method.getBestPTLSolIndex(),
            .initial_temperature    = (double) initial_temperature,
            .final_temperature      = (double) final_temperature,
            .warm_up_success        = warm_up_success,
            .warm_up_elapsed_us     = warm_up_elapsed_us,
        },

        .ls                 = {},
    };
}
