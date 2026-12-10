/** @file       <MURSER/murser.hpp>
 *  @brief		MURSER's instance and schedule.
 *  @date       August 2026.
 *  @author     @HexagonalUniverse
 **/

#pragma once

#if ! defined(__cplusplus)
#error "This is a C++ header file"

#endif


#include <hsched.h>

#include <hlog.hpp>
#include <PTAPI/Problem.hpp>

#include <array>
#include <atomic>
#include <string>
#include <vector>



#if ! defined(HSCHED_VERBOSE_HLOG)
// DEACTIVATING TRACE!
#undef hlog_trace
#define hlog_trace(_, ...)
#endif


// runtime logging activation macro...
// @TODO raise
#define hlog_if(IF_EXPRESSION_, LEVEL_, FMT_MSG_, ...) if (IF_EXPRESSION_) { hlog(LEVEL_, FMT_MSG_ __VA_OPT__(,) __VA_ARGS__); }

// specific for MURSER. convention: `log_` variable that dictates if logging.
#define murser_log(LEVEL_, FMT_MSG_, ...)    hlog_if(log_, HLOG_LEVEL_ ## LEVEL_, FMT_MSG_ __VA_OPT__(,) __VA_ARGS__)



/**
 *  Describes the MURSER problem.
 */
namespace MURSER {


/*
 *
 *  Types
 *
 */

/**
 *  Represents a discrete time on the schedule.
 **/
typedef uint32_t Time;

/**
 *  ...
 **/
typedef uint32_t Resource;

/**
 *  ...
 **/
typedef uint32_t JobID;

/**
 *  ...
 **/
typedef uint32_t MachineID;


// Limit constants.

constexpr Time TIME_MAX          = Time(UINT_MAX);
constexpr JobID NULL_JOB         = JobID(UINT_MAX);
constexpr MachineID NULL_MACHINE = MachineID(UINT_MAX);





/*
 *
 *  Instance, data & serialization
 *
 */

/**
 *  Auxiliary term of the evaluation. Only the search sees it, the problem's objective doesn't.
 *  Each lies in [0, Cmax], except `LSE`, in [0, (scale / beta) ln m].
 */
typedef enum MURSER_EVAL_AUX {
    EVAL_AUX_NONE   = 0,    /**< the objective alone. */
    EVAL_AUX_LOAD   = 1,    /**< machines' mean completion time. */
    EVAL_AUX_QUAD   = 2,    /**< sum C_k^2 / (m Cmax). */
    EVAL_AUX_COUNT  = 3,    /**< Cmax (g - 1) / m, with g machines at Cmax. */
    EVAL_AUX_IDLE   = 4,    /**< machines' mean idle time. */
    EVAL_AUX_LSE    = 5,    /**< (scale / beta) ln sum e^{beta (C_k - Cmax) / scale}. */
} EvalAux;


/** The term's CLI name. */
inline const char * eval_aux_name(const EvalAux eval_aux) noexcept
{
    switch (eval_aux) {
    case EVAL_AUX_NONE:     return "none";
    case EVAL_AUX_LOAD:     return "load";
    case EVAL_AUX_QUAD:     return "quad";
    case EVAL_AUX_COUNT:    return "count";
    case EVAL_AUX_IDLE:     return "idle";
    case EVAL_AUX_LSE:      return "lse";
    }

    return "unknown";
}

/**
 *  @brief      Represents the MURSER problem instance.
 *  @details    Internal.
 */
typedef struct MURSER_Instance {
    /*
     *  Basic properties
     */

    /** M: how many machines are there. */
    uint32_t machine_qtt;

    /** N: how many jobs are there. */
    uint32_t job_qtt;

    /** Processing time of a job in a given machine.
     *  Index order: job -> machine. */
    std::vector<std::vector<Time> > processing_times;

    /** Resource consumption rate.
     *  Indexed by the machine. */
    std::vector<Resource> resc_rates;


    /*
     *  Restrictions
     */

    /** Setup times.
     *  Index order: machine -> job -> job. The diagonal holds the first job's setup (s_0jk in li2025). */
    std::vector<std::vector<std::vector<Time> > > setup_times;

    /** Release times.
     *  Indexed by the job. */
    std::vector<Time> release_times;

    /** Resource ceil. */
    Resource resc_budget;

    /** Penalty per unit of budget ratio exceeded, on the evaluation. Set with the instance, on its makespan's scale. */
    double resc_penalty = 100.0;

    /** Auxiliary term of the evaluation. NONE leaves the objective alone. */
    EvalAux eval_aux = EVAL_AUX_NONE;

    /** Its weight. */
    double eval_weight = 0.0;

    /** LSE's sharpness, relative to `eval_scale`. */
    double eval_beta = 1.0;

    /** Positive time scale of LSE's exponent. Set with the instance. */
    double eval_scale = 1.0;


    /*
     *  Metadata
     */

    struct {
        std::string filename;

        Time stsd_max;
        Time ptime_max;
    } meta;


    /*
     *  Metrics
     */

    /** Setup of `job_id` on `machine_id` right after `previous_job_id`. With @ref NULL_JOB as the previous, it's the first job's setup. */
    [[nodiscard]] inline Time setup(MachineID machine_id, JobID previous_job_id, JobID job_id) const
    {
        return setup_times.at(machine_id).at((previous_job_id == NULL_JOB) ? job_id : previous_job_id).at(job_id);
    }

    /** Soft estimative of how big the problem is; representational size. */
    [[nodiscard]] inline uint64_t dimension(void) const noexcept { return (uint64_t) job_qtt * (uint64_t) machine_qtt; }

    /** Hard compute of how big the problem is. log10( |S| ). */
    inline double search_space_size(double & coefficient, double & exp) const noexcept {
        //  Becomes too big too quickly. Need Arbitrary precision integers!
        //  Transforming it through logarithm let it comparable though...

        //  const uint64_t n = (uint64_t) instance.job_qtt;
        //  const uint64_t mm1 = (uint64_t) instance.machine_qtt - 1llu;
        //  return factorial( n + mm1 ) / factorial( mm1 );

        double accumulator = 0.0;
        for (uint32_t index = 0u; index < job_qtt; ++ index) {
            accumulator += std::log10(
                (double) (machine_qtt + index)
            );
        }


        coefficient = std::pow(10.0, std::modf(accumulator, &exp));
        return accumulator;
    }

} Instance;


/**
 *  Reads a @ref MURSER_Instance from a given file, in the format of li2025.
 *  @param      filename    Path for the instance.
 *  @param      instance    The instance to be filled.
 *  @details    Refers to the https://github.com/19155162659/experimental-data-and-source-code dataset.
 */
int read_instance_from_li2025(const char * filename, MURSER::Instance & instance);


/*
 *
 *  MURSER 'sequence' variant.
 *
 *      The solution will define the permutation of the jobs in each machine.
 *
 */

typedef struct MURSER_MachineStatistics {
    MachineID   machine_id;
    Time        scheduled_jobs;
    Time        completion_time;
    Time        idle_time;
    Time        active_time;
    Time        total_setup_time; // @TODO elevate it to the schedule itself later... total_processing_time, total_idle_time, total_active_time as well...
    Resource    resource_consumption;
} MachineStatistics;


/**
 *  Machine's individual information.
 */
typedef struct MURSER_MachineProperties {
    /** The job sequence on the machine. */
    std::vector<JobID> sequence;

    /** The ID of the machine. */
    MachineID machine_id = NULL_MACHINE;

    /** Time in which the processing on the machine is done. */
    Time completion_time = Time(0u);

    /** Time the machine waits on releases. */
    Time idle_time = Time(0u);

    /** How much resource is consumed by this machine. */
    Resource resource_consumption = Resource(0u);

    /** How many jobs are allocated to this machine. */
    uint32_t allocated = 0u;

    /**
     *  @brief  Retrieves the last job scheduled on the machine, or @ref NULL_JOB if none.
     */
    inline JobID last(void) const noexcept { return sequence.empty() ? NULL_JOB : sequence.back(); }

} MachineProperties;



/**
 *  Represents a MURSER schedule (solution).
 */
typedef struct MURSER_Schedule : public PTAPI::Solution {
    /*
     *  Identification
     */

    // atomic, since schedules get built from several threads (PT replicas, warm-up sampling).
    static std::atomic<uint64_t> _global_solution_id;
    uint64_t solution_id;

    /**
     *  The replica that constructed this lineage. It travels with the solution on PT swaps,
     *  so it tells the lineage's temperature. `UINT32_MAX` if no replica built it.
     */
    uint32_t source_replica = UINT32_MAX;


    /*
     *  Stats.
     */

    /** Tracks the solution's makespan.
     *  Numerical equivalent in `PTAPI::Solution`'s evalSol, but with the `Time` type. */
    Time        makespan = TIME_MAX;

    /** Tracks the makespan's bottleneck machine ID. */
    MachineID   bottleneck_machine = NULL_MACHINE;

    /** Tracks the solution's resource consumption. */
    Resource    resource_consumption = Resource(0u);

    /** Resource consumption ratio. */
    double      resource_ratio = 1.0;

    bool        feasible = false;


    /*
     *  Aggregates over the machines, for the auxiliary term. Kept by delta evaluation.
     */

    /** Machines at the makespan. */
    uint32_t    bottleneck_count = 0u;

    uint64_t    completion_sum      = 0u;   /**< sum C_k. */
    uint64_t    completion_sq_sum   = 0u;   /**< sum C_k^2. */
    uint64_t    idle_sum            = 0u;   /**< sum of the machines' idle times. */

    /** sum e^{beta (C_k - Cmax) / scale}, at least 1. Kept only with LSE. */
    double      lse_sum = 1.0;


    /** Information for each machine. */
    std::vector<MURSER_MachineProperties> machines;

    inline bool is_valid(void) const noexcept override final { return feasible; }


    /*
     *  Representation
     */

    /**
     *  @brief  Print the solution value (makespan) and the sequences.
     *  @param  buffer      The string buffer to write to.
     *  @param  max_count   Maximum to write to the buffer.
     *  @param  compact     If to print it on a single line compactly.
     *  @param  escape      Enable ANSI Escape code for prettier visualization.
     */
    int snprint(const MURSER_Instance & instance, char * buffer, size_t max_count, bool compact = false, bool escape = true) const;

    /**
     *  @brief          Writes the associated Gantt tikz graphic latex file to the solution.
     *  @param instance The instance associated with the solution.
     *  @param filename The filepath to write to.
     *  @returns        0 in success.
     */
    int write_gantt_tikz(const MURSER_Instance & instance_, const char * filename) const;

    /**
     *  @brief          Writes the associated Gantt SVG data.
     *  @param instance The instance associated with the solution.
     *  @param filename The filepath to write to.
     *  @returns        0 in success.
     */
    int write_gantt_svg(const MURSER_Instance & instance, const char * filename) const;


    /*
     *  Canonical
     */

    /**
     *  @brief  Default constructor.
     */
    explicit MURSER_Schedule(void) noexcept;

    /**
     *  ~
     */
    virtual ~MURSER_Schedule(void) = default;

    /**
     *  Copy constructor.
     */
    //MURSER_Schedule(const MURSER_Schedule &);

    /**
     *  Copy assignment.
     */
    //MURSER_Schedule & operator=(const MURSER_Schedule &);

    /**
     *  Move constructor.
     */
    //MURSER_Schedule(MURSER_Schedule &&);

    /**
     *  Move assignment.
     */
    //MURSER_Schedule & operator=(MURSER_Schedule &&);




} Schedule;


/*
 *  Comparing...
 */

inline bool operator>(const MURSER::Schedule & lhs, const MURSER::Schedule & rhs) noexcept
{
    return lhs.evalSol > rhs.evalSol;
}


inline bool operator<(const MURSER::Schedule & lhs, const MURSER::Schedule & rhs) noexcept
{
    return lhs.evalSol < rhs.evalSol;
}


}
