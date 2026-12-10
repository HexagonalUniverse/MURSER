/**
 *  @file       <MURSER/solve/build-and-repair.cpp>
 *  @brief		Build/repair solver.
 *  @date       September 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 40, 70, 150 }
#define HLOG_MODULE_NAME    "Solver-Repair"
#include "solver.hpp"
using namespace MURSER;

static constexpr bool log_ = true;

#include <cmath> // for std::isfinite, on the warm-up's narrowed temperatures.
#include <thread>
#include <PTAPI/ExecTime.hpp>


// Empirical values...
// calibrated on M20_N150, 20 threads, in [us]. i5 13600KF.
static const uint64_t pt_construction_us       = 0llu;
static const uint64_t pt_repair_us             = 114000llu; // single repair for a solution...
static const uint64_t pt_neighbor_us           = 57llu;
static const uint64_t pt_swap_us               = 1000llu;


/** Roughly how long PT takes, in [us]. */
uint64_t Repair_Solver::estimate_execution_time(void) const noexcept
{


    const uint64_t replica_qtt  = parameters.pt.replica_count;
    const uint64_t thread_qtt   = std::min(replica_qtt, (uint64_t) execution_context.thread_qtt);
    const uint64_t busy_thread_factor = ((replica_qtt + thread_qtt - 1u) / thread_qtt); // accounting for the busiest thread.

    const uint64_t construction_time    = (pt_construction_us + pt_repair_us) * replica_qtt;
    const uint64_t search_time          = pt_neighbor_us * busy_thread_factor * (parameters.pt.swap_count * parameters.pt.markov_chain_length);
    const uint64_t overhead_time        = pt_swap_us * parameters.pt.swap_count;

    return construction_time + search_time + overhead_time;
}


MURSER::ExecutionStats MURSER::Repair_Solver::solve(MURSER::Schedule & best_schedule)
{
    // tracks the elapsed time...
    PTAPI::ExecTime exec_time;

    //  Building the solution.
    //  Everything related to repairing is already managed there...
    best_schedule = problem.construction(0u);


    const uint64_t elapsed = exec_time.get_time_us();


    return MURSER::ExecutionStats {
        .execution_id   = 0u,
        .problem        = problem,
        .parameters     = parameters,
        .context        = execution_context,
        .solution       = best_schedule,
        .instance       = problem.get_instance(),

        .execution_time_us  = elapsed,
        .repair_count       = 0u, //problem.get_last_repair_count(), @TODO

        .pt = {
            .sol_index = 0u,
        },

        .ls = {},
    };
}
