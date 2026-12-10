/**
 *  @file       <MURSER/solve/solver.hpp>
 *  @brief		Defines the MURSER solver.
 *  @date       September 2026.
 *  @author     @HexagonalUniverse
 **/

#pragma once

#include "../murser-problem.hpp"
#include "../nhs/operators.hpp"


namespace MURSER {
/*
 *
 *  Warm-up
 *
 */

/** Ben-Ameur's (2004) parameters for @ref warm_up().
 *  Default values are examples from the article.
 *  Not const, since they're bound to the CLI. @ref warm_up() takes them by value anyway. */
struct PT_WarmUpParameters {
    // how many positive transitions to sample.
    // ought to be >= 1. the article tested 20 to 62500, and for high chi_0 a small sample suffices.
    uint32_t sample_count = 1000u;

    // bounds the sampling, as invalid and non-positive transitions don't count.
    uint32_t attempts_per_sample = 20u;

    // wanted acceptance probability at the hottest replica (final temperature).
    double chi_0 = 0.80;

    // stops once |\chi(T_n) - \chi_0| <= this.
    double epsilon = 1.0e-4;

    // just so it doesn't loop forever...
    uint64_t iterations_max = 1000u;


    /** Roughly how long the warm-up takes, in [us]. Only the sampling counts. */
    [[nodiscard]] inline double estimate_time(const uint32_t thread_qtt, const double construction_us,
                                              const double neighbor_us, const double positive_ratio) const noexcept
    {
        const uint64_t sampling_thread_qtt = std::min(sample_count, thread_qtt);
        const uint64_t quota               = (sample_count + sampling_thread_qtt - 1u) / sampling_thread_qtt;
        const double attempts_per_quota    = std::min(1.0 / positive_ratio, (double) attempts_per_sample);

        return (double) quota * attempts_per_quota * (construction_us + neighbor_us);
    }
};


/**
 *  What @ref warm_up() spits out...
 */
struct PT_WarmUpResult {
    bool success = false;

    /** PT's maximum temperature value. */
    double tempr_max = 1.00;
};


/*
 *
 *  Solver
 *
 */

// @TODO this should be part of the PTAPI...
typedef enum PT_TEMPR_DIST {
    PT_TEMPR_DIST_NONE           = 0,
    PT_TEMPR_DIST_LINEAR         = 1,
    PT_TEMPR_DIST_INVERSE_LINEAR = 2,
    PT_TEMPR_DIST_EXP            = 3,
    PT_TEMPR_DIST_GEOMETRICAL    = 4,
} TEMPR_DIST;


enum struct SolverMethod {
    BUILD_AND_REPAIR    = 0,    /**< Just builds a random solution and repairs it. */
    PARALLEL_TEMPERING  = 1,    /**< Solve via Parallel Tempering meta-heuristic. */
    LOCAL_SEARCH        = 2,    /**< Builds, then first-improvement descent over reallocation and swap. */
};


/**
 *  MURSER solver parameters.
 */
struct Parameters {
    /*
     *  Overall control
     */

    uint32_t random_seed          = 78u; // irace's are within [1, 2^31 - 1]
    std::string instance_filename = std::string("none");
    SolverMethod solving_method   = SolverMethod::PARALLEL_TEMPERING;

    /** How many threads the solver uses. 0 takes the hardware's. */
    uint32_t thread_count         = 0u;

    /** If invalid neighbors are discarded (the current solution stays), instead of evaluated with the penalty. */
    bool discard                  = false;

    /** If the constructed solutions are repaired. */
    bool repair                   = true;

    /** Resource penalty, in greedy makespans per unit of budget ratio exceeded. */
    double resc_penalty_weight    = 1.0;

    /** Auxiliary term of the evaluation, its weight and LSE's sharpness. With none, the objective alone. */
    EvalAux eval_aux              = EVAL_AUX_NONE;
    double eval_weight            = 0.0;
    double eval_lse_beta          = 1.0;

    /** Heuristics-related parameters. */
    HeuristicsParameters heuristics;


    /** Output-related parameters.
     *  By default, prints everything and saves the execution. */
    struct {
        /*
         *  Printing
         */

        // Only prints the score on stdout.
        bool print_score        = true;

        // Prints the execution on stderr after it, as saved.
        bool show_stats         = true;

        // Prints the solution with ANSI escape code, on stderr only.
        bool show_escape        = true;


        /*
         *  Saving
         */

        // Saves the relevant execution information for reproducibility.
        bool save_execution     = true;

        // Export solution's  Gantt tikz image at the end.
        bool save_gantt_tikz    = false;

        // Export solution's  Gantt SVG image at the end.
        bool save_gantt_svg     = false;

        // replica's final NHS weights.
        bool save_nhs_weights   = false;

        // If the replicas register their evolution.
        bool track_replica      = false;


        /*
         *  Filenames
         */

        std::string gantt_tikz_filename     = std::string("data/synthetic/best-gantt.tex");
        std::string gantt_svg_filename      = std::string("data/synthetic/best-gantt.svg");
        std::string execution_filename      = std::string("data/synthetic/last-run.out");
        std::string nhs_weights_filename    = std::string("data/synthetic/nhs-weights.csv");
        std::string track_replica_filename  = std::string("data/synthetic/replica-track.csv");
    } output;


    /** Parallel-tempering method related parameters. */
    struct PT {
        /** If to compute the temperature configuration from the instance before running the method. */
        bool warm_up = true;
        PT_WarmUpParameters warm_up_parameters;


        /*
         *  Temperature distribution
         */

        float initial_temperature           = 0.01f;
        float final_temperature             = 2.0f;
        TEMPR_DIST temperature_distribution = PT_TEMPR_DIST_LINEAR;


        /*
         *  Others...
         */

        uint32_t replica_count       = 0u; // when 0, solver fills it...
        uint32_t markov_chain_length = 10u;

        uint32_t swap_count            = 50u;
        uint32_t update_type           = 0;   // 0 none, 1 23%, 2 energy, 3 feedback, 4 23% with the window's rate (ours).
        uint32_t swaps_to_update_tempr = 50u; /**< How many swaps to update the temperatures. */


        /*
         *  Control flags
         */

        bool set_ptl_stop_end = false;
        bool set_time_end     = true;

        float ptl_stop_end_value = 0.1f;
        double time_end_value    = 0.0; // [s]. 0 means li2025's 10 m n / 1000.

    } pt;


    /**
     *  Parses CLI arguments.
     *  @param argc     Arg. count.
     *  @param argsv    Argument strings.
     */
    void parse(int argc, const char ** argsv);
};


/**
 *  System resources the solver decides upon, once, and passes down.
 *  So that the procedures don't query the system themselves.
 */
struct ExecutionContext {
    /** How many threads the solver uses: `--thread-count`, or the hardware's. */
    uint32_t thread_qtt = 1u;

    /** How many virtual threads in the system. */
    uint32_t hardware_thread_qtt = 1u;

    /** Local time the execution started, as "YYYY-MM-DD hh:mm:ss +zzzz"; "unknown" when it can't tell. */
    char timestamp[64] = { 0 };

    /** The host's name and system, or "unknown" when it can't tell. */
    char host[256] = { 0 };

    /** The program's path, as invoked (argv[0]). */
    char program[1024] = { 0 };

    /** The working directory, or "unknown" when it can't tell. */
    char working_directory[1024] = { 0 };
};


/** Queries the system once. `program` is argv[0], and `thread_count` the threads to use (0 for the hardware's). Defined in <execution-context.cpp>. */
ExecutionContext query_execution_context(const char * program, uint32_t thread_count);


struct ExecutionStats {
    // @TODO can't think of a usage but it seems to make sense.
    uint64_t execution_id = 0u;

    /*  References. */
    const MURSER::Problem & problem;
    const MURSER::Parameters & parameters;
    const MURSER::ExecutionContext & context;
    const Schedule & solution;
    const MURSER_Instance & instance;


    /*
     *  General
     */

    /** The execution's time in microseconds. */
    uint64_t execution_time_us;

    /** The best replica's repairs, the ones on the construction the best solution descends from. */
    uint64_t repair_count;


    /*
     *  PT
     */

    struct {
        uint32_t sol_index = 0;

        /** The replica the best solution descends from (@ref Schedule::source_replica). */
        uint32_t best_replica = 0u;

        /** The temperatures the method ran with, whether the given ones, the warm-up's or the defaults. */
        double initial_temperature = 0.0;
        double final_temperature   = 0.0;

        /** If the warm-up's temperatures were taken. Meaningless without the warm-up. */
        bool warm_up_success        = false;
        uint64_t warm_up_elapsed_us = 0u;
    } pt;


    /*
     *  Local search
     */

    struct {
        /** Full passes over both neighborhoods, and the last one finds no improvement on a local optimum. */
        uint64_t passes = 0u;

        /** Improving moves taken, per neighborhood. */
        uint64_t reallocations = 0u;
        uint64_t swaps         = 0u;

        /** If it stopped on a local optimum. False means the time cap. */
        bool local_optimum = false;

        /** The safety cap it ran under [s]. */
        double time_cap_sec = 0.0;
    } ls;


    /** Writes the execution onto `stream`; the solution with ANSI escape codes if `escape`.
     *  @return     0 on success, negative otherwise. */
    int write(FILE * stream, bool escape) const;

    /** Writes the execution onto the file `filename`, never escaped.
     *  @return     0 on success, negative otherwise. */
    int save(const std::string &) const;
};


/** Prints and saves the execution, as the output parameters say.
 *  @return     0 if everything asked for got written, negative otherwise. */
int report_execution(MURSER::Problem & problem, const MURSER::ExecutionStats stats);




struct Solver {

    // References...
    const MURSER::Parameters &          parameters;
    const MURSER::ExecutionContext &    execution_context;
    MURSER::Problem &                   problem;


    explicit Solver(const MURSER::Parameters & parameters_, const MURSER::ExecutionContext & execution_context_, MURSER::Problem & problem_) :
        parameters(parameters_), execution_context(execution_context_), problem(problem_) { }

    virtual uint64_t estimate_execution_time(void) const noexcept = 0;
    virtual MURSER::ExecutionStats solve(MURSER::Schedule & best_schedule) = 0;

    virtual ~Solver(void) = default;
};



/*
 *  ...
 */

struct Repair_Solver : public Solver {
    explicit Repair_Solver(const MURSER::Parameters & parameters_, const MURSER::ExecutionContext & execution_context_, MURSER::Problem & problem_) : Solver(parameters_, execution_context_, problem_) { }
    virtual uint64_t estimate_execution_time(void) const noexcept override;
    virtual MURSER::ExecutionStats solve(MURSER::Schedule & best_schedule) override;
};

struct PT_Solver : public Solver {
    explicit PT_Solver(const MURSER::Parameters & parameters_, const MURSER::ExecutionContext & execution_context_, MURSER::Problem & problem_) : Solver(parameters_, execution_context_, problem_) { }
    virtual uint64_t estimate_execution_time(void) const noexcept override;
    virtual MURSER::ExecutionStats solve(MURSER::Schedule & best_schedule) override;
};

/** Defined in <local-search.cpp>. */
struct LS_Solver : public Solver {
    explicit LS_Solver(const MURSER::Parameters & parameters_, const MURSER::ExecutionContext & execution_context_, MURSER::Problem & problem_) : Solver(parameters_, execution_context_, problem_) { }
    virtual uint64_t estimate_execution_time(void) const noexcept override;
    virtual MURSER::ExecutionStats solve(MURSER::Schedule & best_schedule) override;
};


}
