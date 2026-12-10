/**
 *  @file       <MURSER/solve/solver.cpp>
 *  @brief		Defines the MURSER solver.
 *  @date       September 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 40, 70, 150 }
#define HLOG_MODULE_NAME    "Solver"
#include "solver.hpp"
using namespace MURSER;


static constexpr bool log_ = true;


#include <thread>
#include <PTAPI/ExecTime.hpp>



/**
 *  Decides what to execute based on the parameter's specified `solving_method`.
 */
static inline MURSER::ExecutionStats
solve_(const MURSER::Parameters & parameters, const MURSER::ExecutionContext & context, MURSER::Problem & problem,
       Schedule & schedule)
{
    std::unique_ptr<MURSER::Solver> solver = nullptr;

    switch (parameters.solving_method) { // Dynamic dispatching...
    case MURSER::SolverMethod::BUILD_AND_REPAIR:    solver = std::make_unique<MURSER::Repair_Solver>(parameters, context, problem); break;
    case MURSER::SolverMethod::PARALLEL_TEMPERING:  solver = std::make_unique<MURSER::PT_Solver>(parameters, context, problem); break;
    case MURSER::SolverMethod::LOCAL_SEARCH:        solver = std::make_unique<MURSER::LS_Solver>(parameters, context, problem); break;
    default:    throw std::runtime_error("NYI");
    }


    if (solver != nullptr) {
        MURSER::ExecutionStats stats = solver->solve(schedule);

        // the best replica, where the best solution was built, so its fixes are the best's.
        if (schedule.source_replica < problem.get_replica_count()) {
            stats.pt.best_replica   = schedule.source_replica;
            stats.repair_count      = problem.get_replica_state(stats.pt.best_replica).stats.repairs_count;
        }

        return stats;
    }

    throw std::runtime_error("Invalid solver!");
}


HSCHED_API int
solve_MURSER(int argc, const char ** argsv)
{
    // first thing, which build is running.
    hlog_info("MURSER solver v" HLOG_FMT_UINT "." HLOG_FMT_UINT "." HLOG_FMT_UINT ".",
        MURSER_SOLVER_VERSION_MAJOR, MURSER_SOLVER_VERSION_MINOR, MURSER_SOLVER_VERSION_PATCH);


    /*
     *  Parsing the parameters.
     */

    MURSER::Parameters parameters;

    try {
        parameters.parse(argc, argsv);

    } catch (std::exception & e) {
        murser_log(ERROR, "Couldn't parse CLI arguments: " HLOG_FMT_STRING ".", e.what());
        return - 1;
    }


    /*
     *  Execution context
     */

    // system resources, decided here once.
    const MURSER::ExecutionContext execution_context = MURSER::query_execution_context((argc > 0) ? argsv[0] : NULL, parameters.thread_count);


    // Parametrizing the problem. build & repair and the local search run on a single replica.
    if ((parameters.solving_method == MURSER::SolverMethod::BUILD_AND_REPAIR) ||
        (parameters.solving_method == MURSER::SolverMethod::LOCAL_SEARCH)) {
        parameters.pt.replica_count = 1u;

    } else if (parameters.pt.replica_count == 0u) {
        // the hardware's, not --thread-count's, since that one limits the parallelism and not the method. PT needs two.
        parameters.pt.replica_count = std::max(2u, execution_context.hardware_thread_qtt);
    }


    /*
     *  Problem
     */

    MURSER::Problem problem(MURSER::ProblemParameters{
        .log                    = false,
        .throw_on_failed_repair = true,
        .repair                 = parameters.repair,
        .discard                = parameters.discard,
        .seed                   = parameters.random_seed,
        .heuristics             = parameters.heuristics,
        .resc_penalty_weight    = parameters.resc_penalty_weight,
        .eval_aux               = parameters.eval_aux,
        .eval_weight            = parameters.eval_weight,
        .eval_lse_beta          = parameters.eval_lse_beta,
    });


    /*  Reading the instance. */
    try {
        problem.load_instance(parameters.instance_filename);


    } catch (hlog::exception & e) {
        murser_log(FATAL, "Couldn't read instance " HLOG_FMT_STRING ": " HLOG_FMT_STRING ".",
            parameters.instance_filename.c_str(), e.what());
        return - 2;
    }


    {   /*  Instance's size. */
        const auto & instance = problem.get_instance();
        const uint64_t problem_dimension = instance.dimension();

        if (problem_dimension == 0u) {
            murser_log(FATAL, "Abnormal behavior: instance's dimension is zero!");
            return - 3;
        }


        double ss_exp, ss_coefficient;
        const double search_space = instance.search_space_size(ss_coefficient, ss_exp);
        (void) search_space;

        murser_log(INFO, "Instance: " HLOG_FMT_STRING ". Problem's dimension: " HLOG_FMT_UINT ". Search space: " HLOG_FMT_DOUBLE " x 10^" HLOG_FMT_UINT ".",
            instance.meta.filename.c_str(),
            problem_dimension, ss_coefficient, (uint32_t) ss_exp);
    }


    // after loading the instance, s.t. we don't unnecessarily allocate bunch of stuff...
    // once, since repeats keep advancing the same streams.
    problem.init_replicas(parameters.pt.replica_count, parameters.output.track_replica);


    {
        // Base schedule.
        Schedule schedule;
        MURSER::ScheduleDecoder(problem.get_instance()).init(schedule);

        try {
            /*  Executing. */
            MURSER::ExecutionStats stats = solve_(parameters, execution_context, problem, schedule);


            /*  Reporting it. A run without its outputs isn't a successful one. */
            if (report_execution(problem, stats) != 0) {
                return - 5;
            }

        } catch (std::exception & e) {
            // too general. don't care.
            murser_log(ERROR, "Exception: " HLOG_FMT_STRING ".", e.what());
            return - 4;
        }

    }; // before: "while ((exec_it ++) < parameters.repeat)"


    //  OLD STUFF fuck it
    if (0 && parameters.solving_method == MURSER::SolverMethod::PARALLEL_TEMPERING) {
        // NHS stats, per replica and structure (index as in nhs_build_structures).
        uint64_t total_construction_elapsed_us  = 0u;
        uint64_t total_repair_elapsed_us        = 0u;

        for (uint32_t replica_index = 0u; replica_index < problem.get_replica_count(); ++ replica_index) {
            const auto & replica        = problem.get_replica_state(replica_index);

            if (0) {
                murser_log(DEBUG, "Construction: " HLOG_FMT_UINT64 " [us], repair: " HLOG_FMT_UINT64 " [us]",
                    replica.stats.construction_elapsed_us,
                    replica.stats.repair_elapsed_us);
            }

            total_construction_elapsed_us   += replica.stats.construction_elapsed_us;
            total_repair_elapsed_us         += replica.stats.repair_elapsed_us;
        }

        const double rc = (double) problem.get_replica_count();
        const double avg_cs_time_seconds        = (((double) total_construction_elapsed_us) / rc) / 1.0e6;
        const double avg_repair_time_seconds    = (((double) total_repair_elapsed_us) / rc) / 1.0e6;
        murser_log(DEBUG, "Avg. construction time / replica: " HLOG_FMT_DOUBLE " [s].", avg_cs_time_seconds);
        murser_log(DEBUG, "Avg. repair time / replica: " HLOG_FMT_DOUBLE " [s].", avg_repair_time_seconds);
    }


    return 0;
}
