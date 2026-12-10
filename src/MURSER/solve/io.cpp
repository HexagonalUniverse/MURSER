/**
 *  @file       <MURSER/solve/io.cpp>
 *  @brief		The solver's input, from the arguments, and its output, the reports and files.
 *  @date       September 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 40, 70, 150 }
#define HLOG_MODULE_NAME    "Solver"
#include "solver.hpp"
using namespace MURSER;


static constexpr bool log_ = true;


/*
 *
 *  Input: parsing arguments.
 *
 */

#include <CLI/CLI11.hpp>


/**
 *  Validate the parameters after parsing them.
 */
static void validate_parameters_(Parameters & parameters)
{

    {   // temperatures. an unset (< 0) final one comes from the warm-up, else from the defaults, as does the initial one.

        const float default_initial_temperature     =  + 0.01f;
        const float default_final_temperature       =  + 2.0f;

        const bool set_initial_tempr    = parameters.pt.initial_temperature >= 0.0f;
        const bool set_final_tempr      = parameters.pt.final_temperature >= 0.0f;

        if (set_final_tempr && parameters.pt.warm_up) {
            // nothing left for the warm-up to compute.
            murser_log(WARNING, "Set the final temperature (" HLOG_FMT_FLOAT "): skipping the warm-up.",
                parameters.pt.final_temperature);

            // SETTING IT OFF!
            parameters.pt.warm_up = false;
        }


        // default temperature values...
        if (! set_initial_tempr) {
            parameters.pt.initial_temperature = default_initial_temperature;
        }

        if (! parameters.pt.warm_up) {

            if (! set_final_tempr) {
                parameters.pt.final_temperature = default_final_temperature;
            }
        }
    }


    if ((! parameters.repair) && parameters.discard) {
        throw CLI::ValidationError("--repair", "false requires --discard-invalid false");
    }
}


/**
 *  Via CLI11 API.
 */
static void
parse_cli_parameters_(Parameters & parameters, int argc, const char ** argsv)
{
    CLI::App app("MURSER solver parameters");


    /*
     *  Overall control
     */

    app.add_option("--random-seed", parameters.random_seed);
    // 0: build & repair, 1: PT, 2: local search.
    app.add_option("--solving-method", parameters.solving_method)->check(CLI::Range(0, 2));
    app.add_option("--instance-filename", parameters.instance_filename);
    app.add_option("--thread-count", parameters.thread_count); // 0 takes the hardware's.
    app.add_option("--resc-penalty-weight", parameters.resc_penalty_weight)->check(CLI::NonNegativeNumber);
    app.add_option("--eval-aux", parameters.eval_aux)->transform(CLI::CheckedTransformer(std::map<std::string, MURSER::EvalAux> {
        { "none", MURSER::EVAL_AUX_NONE }, { "load", MURSER::EVAL_AUX_LOAD }, { "quad", MURSER::EVAL_AUX_QUAD },
        { "count", MURSER::EVAL_AUX_COUNT }, { "idle", MURSER::EVAL_AUX_IDLE }, { "lse", MURSER::EVAL_AUX_LSE },
    }, CLI::ignore_case));
    app.add_option("--eval-weight", parameters.eval_weight)->check(CLI::NonNegativeNumber);
    app.add_option("--eval-lse-beta", parameters.eval_lse_beta)->check(CLI::PositiveNumber);
    app.add_option("--discard-invalid", parameters.discard);
    app.add_option("--repair", parameters.repair);

    // 1: random, 2: biased.
    app.add_option("--repair-method", parameters.heuristics.repair_method)->check(CLI::Range(1, 2));


    /*
     *  Heuristics
     */

    BiasedRepairWeights & biased_weights = parameters.heuristics.biased_weights;

    // Constructive.
    app.add_option("--cs-gr-alpha", parameters.heuristics.gr_alpha)->check(CLI::Range(0.0, 1.0));
    app.add_option("--cs-seed", parameters.heuristics.construction_seed); // 0 uses the replica's rng.
    app.add_option("--cs-alternate", parameters.heuristics.cs_alternate);
    app.add_option("--cs-first-greedy", parameters.heuristics.cs_first_greedy);

    // NHS weights.
    app.add_option("--nhs-reward-best", parameters.heuristics.nhs_reward_best)->check(CLI::Range(0.0, 1.0));
    app.add_option("--nhs-reward-improved", parameters.heuristics.nhs_reward_improved)->check(CLI::Range(0.0, 1.0));
    app.add_option("--nhs-reward-accepted", parameters.heuristics.nhs_reward_accepted)->check(CLI::Range(0.0, 1.0));
    app.add_option("--nhs-penalty-rejected", parameters.heuristics.nhs_penalty_rejected)->check(CLI::Range(0.0, 1.0));
    app.add_option("--nhs-penalty-discarded", parameters.heuristics.nhs_penalty_discarded)->check(CLI::Range(0.0, 1.0));
    app.add_option("--nhs-penalty-no-move", parameters.heuristics.nhs_penalty_no_move)->check(CLI::Range(0.0, 1.0));
    app.add_option("--nhs-update-period", parameters.heuristics.nhs_update_period)->check(CLI::PositiveNumber);

    // bit i for the i-th structure of nhs_build_mvops (transfer, swap, RCT swap, RCT transfer, BM random), never empty.
    app.add_option("--nhs-mask", parameters.heuristics.nhs_mask)->check(CLI::Range(1u, 0x1Fu));

    // Repair biased weights: job selection.
    app.add_option("--bw-job-selection-combination",biased_weights.job_selection.combination)->check(CLI::Range(0, 1));
    app.add_option("--bw-job-selection-w-option", biased_weights.job_selection.w_option);
    app.add_option("--bw-job-selection-w-execution", biased_weights.job_selection.w_execution);
    app.add_option("--bw-job-selection-w-resource", biased_weights.job_selection.w_resource);

    // Repair biased weights: machine selection.
    app.add_option("--bw-machine-selection-combination", biased_weights.machine_selection.combination)->check(CLI::Range(0, 1));
    app.add_option("--bw-machine-selection-w-execution", biased_weights.machine_selection.w_execution);
    app.add_option("--bw-machine-selection-w-resource", biased_weights.machine_selection.w_resource);
    app.add_option("--bw-machine-selection-w-workload", biased_weights.machine_selection.w_workload);
    app.add_option("--bw-machine-selection-w-density", biased_weights.machine_selection.w_density);
    app.add_option("--bw-machine-selection-w-span", biased_weights.machine_selection.w_span);
    app.add_option("--bw-machine-selection-w-load", biased_weights.machine_selection.w_load);

    // Repair biased weights: index selection.
    app.add_option("--bw-index-selection-combination",biased_weights.index_selection.combination)->check(CLI::Range(0, 1));
    app.add_option("--bw-index-selection-w-release", biased_weights.index_selection.w_release);
    app.add_option("--bw-index-selection-w-start", biased_weights.index_selection.w_start);
    app.add_option("--bw-index-selection-w-idle-occupation", biased_weights.index_selection.w_idle_occupation);
    app.add_option("--bw-index-selection-w-insertion-idle", biased_weights.index_selection.w_insertion_idle);
    app.add_option("--bw-index-selection-w-insert", biased_weights.index_selection.w_insert);


    /*
     *  Output
     */

    // Printing.
    app.add_option("--output-print-score", parameters.output.print_score);
    app.add_option("--output-show-stats", parameters.output.show_stats);
    app.add_option("--output-show-escape", parameters.output.show_escape);

    // Saving options.
    app.add_option("--output-save-execution", parameters.output.save_execution);
    app.add_option("--output-save-gantt-tikz", parameters.output.save_gantt_tikz);
    app.add_option("--output-save-gantt-svg", parameters.output.save_gantt_svg);
    app.add_option("--output-save-nhs-weights", parameters.output.save_nhs_weights);

    // Filenames.
    app.add_option("--output-gantt-tikz-filename", parameters.output.gantt_tikz_filename);
    app.add_option("--output-gantt-svg-filename", parameters.output.gantt_svg_filename);
    app.add_option("--output-execution-filename", parameters.output.execution_filename);
    app.add_option("--output-nhs-weights-filename", parameters.output.nhs_weights_filename);

    // Tracking.
    app.add_option("--track-replica", parameters.output.track_replica);
    app.add_option("--output-track-replica-filename", parameters.output.track_replica_filename);


    /*
     *  Parallel tempering
     */

    // Warm-up.
    app.add_option("--pt-warm-up", parameters.pt.warm_up);
    app.add_option("--pt-warm-up-sample-count", parameters.pt.warm_up_parameters.sample_count);
    app.add_option("--pt-warm-up-attempts-per-sample", parameters.pt.warm_up_parameters.attempts_per_sample);
    app.add_option("--pt-warm-up-chi-0",parameters.pt.warm_up_parameters.chi_0);
    app.add_option("--pt-warm-up-epsilon", parameters.pt.warm_up_parameters.epsilon);
    app.add_option("--pt-warm-up-iterations-max", parameters.pt.warm_up_parameters.iterations_max);

    // Temperature distribution.
    parameters.pt.initial_temperature   = - 1.0f;
    parameters.pt.final_temperature     = - 1.0f;
    app.add_option("--pt-initial-temperature", parameters.pt.initial_temperature);
    app.add_option("--pt-final-temperature", parameters.pt.final_temperature);
    app.add_option("--pt-temperature-distribution", parameters.pt.temperature_distribution)->check(CLI::Range(0, 4));

    // Temperature update.
    CLI::Option * const swap_count_option = app.add_option("--pt-swap-count", parameters.pt.swap_count);
    app.add_option("--pt-update-type", parameters.pt.update_type);
    app.add_option("--pt-swaps-to-update-temperature", parameters.pt.swaps_to_update_tempr);

    // Replica.
    parameters.pt.replica_count = 0u;
    app.add_option("--pt-replica-count", parameters.pt.replica_count);
    CLI::Option * const mcl_option = app.add_option("--pt-markov-chain-length", parameters.pt.markov_chain_length);

    // budget in steps per replica (mcl * swap count). given with one of them, it sets the other.
    uint32_t budget = 0u;
    CLI::Option * const budget_option = app.add_option("--pt-budget", budget);

    // Stop conditions.
    app.add_option("--pt-set-ptl-stop-end", parameters.pt.set_ptl_stop_end);
    app.add_option("--pt-set-time-end", parameters.pt.set_time_end);
    app.add_option("--pt-ptl-stop-end-value", parameters.pt.ptl_stop_end_value);
    app.add_option("--pt-time-end-value", parameters.pt.time_end_value);


    /*
     *  Executing the parsing.
     */

    app.parse(argc, argsv);

    if (budget_option->count() > 0u) {
        const bool set_swap_count   = swap_count_option->count() > 0u;
        const bool set_mcl          = mcl_option->count() > 0u;

        if (set_swap_count == set_mcl) {
            throw CLI::ValidationError("--pt-budget", "takes exactly one of --pt-swap-count and --pt-markov-chain-length");
        }

        const uint32_t given    = set_swap_count ? parameters.pt.swap_count : parameters.pt.markov_chain_length;
        const uint32_t derived  = (given == 0u) ? 0u : (budget / given);

        if (derived == 0u) {
            throw CLI::ValidationError("--pt-budget", "must be at least the given swap count or mcl, both positive");
        }

        if (set_swap_count) {
            parameters.pt.markov_chain_length = derived;
        } else {
            parameters.pt.swap_count = derived;
        }
    }

    validate_parameters_(parameters);
}


void MURSER::Parameters::parse(int argc, const char ** argvs)
{
    // default state
    // (now, other than the random seed, in the structure itself...)
    random_seed         = std::random_device{}();


    // actually parsing...
    parse_cli_parameters_(* this, argc, argvs);


    // Reporting state.
    murser_log(INFO, "Random seed: " HLOG_FMT_UINT ".", random_seed);
    if (solving_method == MURSER::SolverMethod::PARALLEL_TEMPERING) {
        murser_log(INFO, "Solving via: " HLOG_FMT_STRING ". Running budget: " HLOG_FMT_UINT " [u.].",
            "PT", (uint32_t) (pt.markov_chain_length * pt.swap_count));
    }



    // DEPRECATED, abandoned idea...
    if (false) { // Fallback to retrieve them in data file.
        try {
            std::ifstream file("data/biased-weights.txt");
            heuristics.biased_weights.read(file);
            murser_log(INFO, "Read biased repair weights");

        } catch (const std::exception & e) {
            // Catch any exception...
            // Possibly, file doesn't exists or parsing error.
            murser_log(ERROR, "Couldn't read weight data file: " HLOG_FMT_STRING ".", e.what());
        }
    }
}





/*
 *
 *  Output
 *
 */

#include <stdio.h>
#include <fstream>
#include <iostream>


static char solution_string_buffer[1024 * 16] = { 0 };


/**
 *  Prints, per replica, what its state already holds, as a CSV table.
 *  NHS counts are summed over the structures, and "rejected" is by the Metropolis criterion.
 */
static void print_replica_stats_(const MURSER::Problem & problem, FILE * const out_stream)
{
    fprintf(out_stream, "\n\n=== Replica stats ===\n");
    fprintf(out_stream,
        "replica,temperature,eval-constructed,eval-repaired,eval-best,best-index,repairs,"
        "construction-us,repair-us,nhs-calls,nhs-no-move,nhs-infeasible,nhs-rejected,best-us\n");

    for (uint32_t replica_index = 0u; replica_index < problem.get_replica_count(); ++ replica_index) {
        const auto & state = problem.get_replica_state(replica_index);
        const auto & rs    = state.stats;

        uint64_t calls = 0u, no_move = 0u, infeasible = 0u, rejected = 0u;
        for (const MURSER::NHS_Stats & nhs_stats : state.nhs.get_stats()) {
            calls       += nhs_stats.calls;
            no_move     += nhs_stats.no_move;
            infeasible  += nhs_stats.discarded_neighbors;
            rejected    += nhs_stats.discarded_neighbors_pt;
        }

        fprintf(out_stream, "%u,%.17g,%.17g,%.17g,%.17g,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu\n",
            (uint32_t) state.replica_id,
            rs.temperature_,
            rs.after_construction.evalSol,
            rs.after_repair.evalSol,
            rs.best_schedule.evalSol,
            (unsigned long long) rs.best_index_,
            (unsigned long long) rs.repairs_count,
            (unsigned long long) rs.construction_elapsed_us,
            (unsigned long long) rs.repair_elapsed_us,
            (unsigned long long) calls,
            (unsigned long long) no_move,
            (unsigned long long) infeasible,
            (unsigned long long) rejected,
            (unsigned long long) rs.best_elapsed_us_);
    }
}


static void print_stats_(const MURSER::ExecutionStats stats, FILE * const out_stream)
{
    const auto & problem = stats.problem;
    const auto & solution = stats.solution;


    /*  Gathering statistics. */
    uint64_t total_idle_time    = 0u;
    uint64_t total_setup_times  = 0u;

    const MURSER::ScheduleDecoder decoder(problem.get_instance());
    for (const auto & machine : solution.machines) {
        const auto machine_stats = decoder.stats(solution, machine.machine_id);
        total_idle_time     += machine_stats.idle_time;
        total_setup_times   += machine_stats.total_setup_time;
    }


    fprintf(out_stream, "=== Stats ===\n");
    fprintf(out_stream, "Makespan: %u [T]\n",   (uint32_t) solution.makespan);
    fprintf(out_stream, "Waste: %u [U]\n",      (uint32_t) solution.resource_consumption);
    fprintf(out_stream, "Fixes: %u [u.]\n",     (uint32_t) stats.repair_count);
    fprintf(out_stream, "Idle: %u [T]\n",       (uint32_t) total_idle_time);
    fprintf(out_stream, "Setup: %u [T]\n",      (uint32_t) total_setup_times);
    fprintf(out_stream, "Total elapsed: %zu [us]\n",  (size_t) stats.execution_time_us);

    if (stats.parameters.solving_method == MURSER::SolverMethod::PARALLEL_TEMPERING) {
        const char * const warm_up_outcome = (! stats.parameters.pt.warm_up) ? "off" :
            (stats.pt.warm_up_success ? "success" : "failed");

        fprintf(out_stream, "\n\n=== PT stats ===\n");
        fprintf(out_stream, "PT index: %u [u.]\n", stats.pt.sol_index);
        fprintf(out_stream, "Best replica: %u\n", stats.pt.best_replica);
        fprintf(out_stream, "Initial temperature: %.17g\n", stats.pt.initial_temperature);
        fprintf(out_stream, "Final temperature: %.17g\n", stats.pt.final_temperature);
        fprintf(out_stream, "Warm-up: %s\n", warm_up_outcome);
        fprintf(out_stream, "Warm-up elapsed: %llu [us]\n", (unsigned long long) stats.pt.warm_up_elapsed_us);
    }

    if (stats.parameters.solving_method == MURSER::SolverMethod::LOCAL_SEARCH) {
        fprintf(out_stream, "\n\n=== LS stats ===\n");
        fprintf(out_stream, "Passes: %llu\n", (unsigned long long) stats.ls.passes);
        fprintf(out_stream, "Reallocations: %llu\n", (unsigned long long) stats.ls.reallocations);
        fprintf(out_stream, "Swaps: %llu\n", (unsigned long long) stats.ls.swaps);
        fprintf(out_stream, "Stop: %s\n", stats.ls.local_optimum ? "local optimum" : "time cap");
        fprintf(out_stream, "Time cap: %.17g [s]\n", stats.ls.time_cap_sec);
    }

    print_replica_stats_(problem, out_stream);
}



int MURSER::ExecutionStats::write(FILE * const stream, const bool escape) const
{
    // header, with what it is and the execution context.
    fprintf(stream,
        "MURSER solver output file\n"
        "Timestamp: %s\n"
        "Host: \"%s\"\n"
        "Program: \"%s\"\n"
        "Working directory: \"%s\"\n"
        "Virtual threads: %u\n"
        "Threads used: %u\n"
        "\n",
        context.timestamp,
        context.host,
        context.program,
        context.working_directory,
        context.hardware_thread_qtt,
        context.thread_qtt
        );


    // Solution. a cut one couldn't be read back.
    if (solution.snprint(instance, solution_string_buffer, sizeof(solution_string_buffer), false, escape) != 0) {
        return - 3;
    }

    fprintf(stream,
        "Solution:\n"
        "%s\n"
        "\n"
        "\n",
        solution_string_buffer);


    // Stats.
    print_stats_(* this, stream);

    // Parameters as in CLI
    const MURSER::HeuristicsParameters & heuristics = parameters.heuristics;
    const MURSER::BiasedRepairWeights & bw = heuristics.biased_weights;
    const auto & wu = parameters.pt.warm_up_parameters;

    fprintf(stream,
        "\n"
        "\n"
        "=== Parameters ===\n"
        "instance-filename: \"%s\"\n"
        "random-seed: %llu\n"
        "thread-count: %u\n"
        "solving-method: %d\n"
        "resc-penalty-weight: %.17g\n"
        "eval-aux: %s\n"
        "eval-weight: %.17g\n"
        "eval-lse-beta: %.17g\n"
        "discard-invalid: %d\n"
        "repair: %d\n"
        "repair-method: %d\n"
        "\n"
        "cs-gr-alpha: %.17g\n"
        "cs-alternate: %d\n"
        "cs-first-greedy: %d\n"
        "\n"
        "nhs-reward-best: %.17g\n"
        "nhs-reward-improved: %.17g\n"
        "nhs-reward-accepted: %.17g\n"
        "nhs-penalty-rejected: %.17g\n"
        "nhs-penalty-discarded: %.17g\n"
        "nhs-penalty-no-move: %.17g\n"
        "nhs-update-period: %u\n"
        "nhs-mask: %u\n"
        "\n",
        instance.meta.filename.c_str(),
        (unsigned long long) parameters.random_seed,
        parameters.thread_count,
        (int) parameters.solving_method,
        parameters.resc_penalty_weight,
        MURSER::eval_aux_name(parameters.eval_aux),
        parameters.eval_weight,
        parameters.eval_lse_beta,
        (int) parameters.discard,
        (int) parameters.repair,
        (int) heuristics.repair_method,
        heuristics.gr_alpha,
        (int) heuristics.cs_alternate,
        (int) heuristics.cs_first_greedy,
        heuristics.nhs_reward_best,
        heuristics.nhs_reward_improved,
        heuristics.nhs_reward_accepted,
        heuristics.nhs_penalty_rejected,
        heuristics.nhs_penalty_discarded,
        heuristics.nhs_penalty_no_move,
        heuristics.nhs_update_period,
        heuristics.nhs_mask
        );

    fprintf(stream,
        "bw-job-selection-combination: %d\n"
        "bw-job-selection-w-option: %.17g\n"
        "bw-job-selection-w-execution: %.17g\n"
        "bw-job-selection-w-resource: %.17g\n"
        "bw-machine-selection-combination: %d\n"
        "bw-machine-selection-w-execution: %.17g\n"
        "bw-machine-selection-w-resource: %.17g\n"
        "bw-machine-selection-w-workload: %.17g\n"
        "bw-machine-selection-w-density: %.17g\n"
        "bw-machine-selection-w-span: %.17g\n"
        "bw-machine-selection-w-load: %.17g\n"
        "bw-index-selection-combination: %d\n"
        "bw-index-selection-w-release: %.17g\n"
        "bw-index-selection-w-start: %.17g\n"
        "bw-index-selection-w-idle-occupation: %.17g\n"
        "bw-index-selection-w-insertion-idle: %.17g\n"
        "bw-index-selection-w-insert: %.17g\n"
        "\n",
        (int) bw.job_selection.combination,
        bw.job_selection.w_option,
        bw.job_selection.w_execution,
        bw.job_selection.w_resource,
        (int) bw.machine_selection.combination,
        bw.machine_selection.w_execution,
        bw.machine_selection.w_resource,
        bw.machine_selection.w_workload,
        bw.machine_selection.w_density,
        bw.machine_selection.w_span,
        bw.machine_selection.w_load,
        (int) bw.index_selection.combination,
        bw.index_selection.w_release,
        bw.index_selection.w_start,
        bw.index_selection.w_idle_occupation,
        bw.index_selection.w_insertion_idle,
        bw.index_selection.w_insert
        );

    // the temperatures are the given ones, but a successful warm-up overrides the final one.
    fprintf(stream,
        "pt-warm-up: %d\n"
        "pt-warm-up-sample-count: %u\n"
        "pt-warm-up-attempts-per-sample: %u\n"
        "pt-warm-up-chi-0: %.17g\n"
        "pt-warm-up-epsilon: %.17g\n"
        "pt-warm-up-iterations-max: %llu\n"
        "pt-initial-temperature: %.17g\n"
        "pt-final-temperature: %.17g\n"
        "pt-temperature-distribution: %d\n"
        "pt-swap-count: %u\n"
        "pt-update-type: %u\n"
        "pt-swaps-to-update-temperature: %u\n"
        "pt-replica-count: %u\n"
        "pt-markov-chain-length: %u\n"
        "pt-set-ptl-stop-end: %d\n"
        "pt-set-time-end: %d\n"
        "pt-ptl-stop-end-value: %.17g\n"
        "pt-time-end-value: %.17g\n"
        "\n",
        (int) parameters.pt.warm_up,
        wu.sample_count,
        wu.attempts_per_sample,
        wu.chi_0,
        wu.epsilon,
        (unsigned long long) wu.iterations_max,
        (double) parameters.pt.initial_temperature,
        (double) parameters.pt.final_temperature,
        (int) parameters.pt.temperature_distribution,
        parameters.pt.swap_count,
        parameters.pt.update_type,
        parameters.pt.swaps_to_update_tempr,
        parameters.pt.replica_count,
        parameters.pt.markov_chain_length,
        (int) parameters.pt.set_ptl_stop_end,
        (int) parameters.pt.set_time_end,
        (double) parameters.pt.ptl_stop_end_value,
        parameters.pt.time_end_value
        );

    const auto & output = parameters.output;
    fprintf(stream,
        "track-replica: %d\n"
        "output-execution-filename: \"%s\"\n",
        (int) output.track_replica,
        output.execution_filename.c_str()
        );

    if (output.track_replica) {
        fprintf(stream, "output-track-replica-filename: \"%s\"\n", output.track_replica_filename.c_str());
    }

    // the other filenames, only if their files are written.
    if (output.save_gantt_tikz) {
        fprintf(stream, "output-gantt-tikz-filename: \"%s\"\n", output.gantt_tikz_filename.c_str());
    }

    if (output.save_gantt_svg) {
        fprintf(stream, "output-gantt-svg-filename: \"%s\"\n", output.gantt_svg_filename.c_str());
    }

    if (output.save_nhs_weights) {
        fprintf(stream, "output-nhs-weights-filename: \"%s\"\n", output.nhs_weights_filename.c_str());
    }

    // any failed fprintf above.
    return (ferror(stream) != 0) ? - 2 : 0;
}


int MURSER::ExecutionStats::save(const std::string & filename) const
{
    FILE * const stream = fopen(filename.c_str(), "w");
    if (stream == NULL) {
        return - 1;
    }

    int result = write(stream, false);

    if ((fclose(stream) != 0) && (result == 0)) {
        result = - 2;
    }

    return result;
}


/**
 *  @brief      Writes every replica's @ref TrackRegistry evolution onto `filename`.
 *  @details    CSV, one row per registry: `replica,index,eval,resource,makespan,transited,source_replica,temperature,objective`.
 *              `index` is the registry's position within its replica, and `source_replica` is the solution's lineage
 *              (@ref Schedule::source_replica), which moves across replicas on PT swaps.
 *  @return     0 on success, negative otherwise.
 */
static int write_replica_track(MURSER::Problem & problem, const std::string & filename)
{
    int result = 0;

    FILE * const stream = fopen(filename.c_str(), "w");
    if (stream == NULL) {
        return - 1;
    }

    if (fprintf(stream, "replica,index,eval,resource,makespan,transited,source_replica,temperature,objective\n") < 0) {
        result = - 2;
        goto CLEANUP;
    }

    for (uint32_t replica_index = 0u; replica_index < problem.get_replica_count(); ++ replica_index) {
        const auto & state      = problem.get_replica_state(replica_index);
        const auto & registries = state.stats.registries;

        for (size_t index = 0u; index < registries.size(); ++ index) {
            const TrackRegistry & registry = registries[index];

            if (fprintf(stream, "%u,%zu,%.17g,%u,%u,%u,%u,%.17g,%.17g\n",
                    (uint32_t) state.replica_id,
                    index,
                    registry.eval,
                    (uint32_t) registry.resource_consumption,
                    (uint32_t) registry.makespan,
                    (uint32_t) registry.transited,
                    registry.source_replica,
                    registry.temperature,
                    registry.objective) < 0) {
                result = - 2;
                goto CLEANUP;
            }
        }
    }

    hlog_info("Replica track written on " HLOG_FMT_STRING ".", filename.c_str());

CLEANUP:
    fclose(stream);
    return result;
}


/**
 *  @brief      Writes every replica's final NHS weights onto `filename`.
 *  @details    CSV, one row per (replica, structure): `replica,structure,probability`, then its @ref NHS_Stats counts.
 *              `structure` is the index in the full @ref nhs_build_mvops, whatever the mask.
 *  @return     0 on success, negative otherwise.
 */
static int write_nhs_weights(MURSER::Problem & problem, const std::string & filename)
{
    int result = 0;

    const uint32_t mask = problem.get_parameters().heuristics.nhs_mask;

    FILE * const stream = fopen(filename.c_str(), "w");
    if (stream == NULL) {
        return - 1;
    }

    if (fprintf(stream, "replica,structure,probability,calls,no-move,flat-makespan,flat-eval,improved-makespan,improved-eval\n") < 0) {
        result = - 2;
        goto CLEANUP;
    }

    for (uint32_t replica_index = 0u; replica_index < problem.get_replica_count(); ++ replica_index) {
        const auto & state          = problem.get_replica_state(replica_index);
        const auto & probabilities  = state.nhs.get_weights().get_probabilities();
        const auto & structure_stats = state.nhs.get_stats();

        // the i-th active structure is the i-th bit on.
        uint32_t structure_id = 0u;

        for (size_t index = 0u; index < probabilities.size(); ++ index) {
            while ((mask & (1u << structure_id)) == 0u) {
                ++ structure_id;
            }

            const MURSER::NHS_Stats & s = structure_stats.at(index);

            if (fprintf(stream, "%u,%u,%.17g,%llu,%llu,%llu,%llu,%llu,%llu\n",
                    (uint32_t) state.replica_id,
                    structure_id,
                    probabilities[index],
                    (unsigned long long) s.calls,
                    (unsigned long long) s.no_move,
                    (unsigned long long) s.flat_makespan,
                    (unsigned long long) s.flat_eval,
                    (unsigned long long) s.improved_makespan,
                    (unsigned long long) s.improved_eval) < 0) {
                result = - 2;
                goto CLEANUP;
            }

            ++ structure_id;
        }
    }

    hlog_info("NHS weights written on " HLOG_FMT_STRING ".", filename.c_str());

CLEANUP:
    fclose(stream);
    return result;
}


int MURSER::report_execution(MURSER::Problem & problem, const MURSER::ExecutionStats stats)
{
    // aliases...
    const auto & parameters = stats.parameters;
    const auto & solution   = stats.solution;

    // stays 0 only if everything asked for got written.
    int result = 0;


    // The score.
    // "Print score" refers to just outputting the numerical score on stdout.
    // iRace, for instance, uses the stdout output number to evaluate the run.
    if (parameters.output.print_score) {
        fprintf(stdout, "%lf\n", MURSER::ScheduleDecoder(problem.get_instance()).objective(solution));
    }


    // the execution, as saved, goes on stderr, since stdout holds the score.
    if (parameters.output.show_stats && (stats.write(stderr, parameters.output.show_escape) != 0)) {
        murser_log(ERROR, "Couldn't print the execution on stderr.");
        result = - 1;
    }


    /*
     *  Saving on disk
     */

    if (parameters.output.save_gantt_tikz && (solution.write_gantt_tikz(problem.get_instance(), parameters.output.gantt_tikz_filename.c_str()) != 0)) {
        murser_log(ERROR, "Couldn't write Gantt TikZ " HLOG_FMT_STRING ".", parameters.output.gantt_tikz_filename.c_str());
        result = - 1;
    }


    if (parameters.output.save_gantt_svg && (solution.write_gantt_svg(problem.get_instance(), parameters.output.gantt_svg_filename.c_str()) != 0)) {
        murser_log(ERROR, "Couldn't write Gantt SVG " HLOG_FMT_STRING ".", parameters.output.gantt_svg_filename.c_str());
        result = - 1;
    }


    if (parameters.output.save_execution && (stats.save(parameters.output.execution_filename) != 0)) {
        murser_log(ERROR, "Couldn't write execution " HLOG_FMT_STRING ".", parameters.output.execution_filename.c_str());
        result = - 1;
    }


    if (parameters.output.save_nhs_weights && (write_nhs_weights(problem, parameters.output.nhs_weights_filename) != 0)) {
        murser_log(ERROR, "Couldn't write NHS weights " HLOG_FMT_STRING ".", parameters.output.nhs_weights_filename.c_str());
        result = - 1;
    }


    if (parameters.output.track_replica && (write_replica_track(problem, parameters.output.track_replica_filename) != 0)) {
        murser_log(ERROR, "Couldn't write replica track " HLOG_FMT_STRING ".", parameters.output.track_replica_filename.c_str());
        result = - 1;
    }

    return result;
}
