/** @file       <MURSER/murser-problem.hpp>
 *  @brief		MURSER's problem for the PT, with its replicas, constructive heuristics and parameters.
 *  @date       August 2026.
 *  @author     @HexagonalUniverse
 **/


#pragma once

#include "murser.hpp"
#include "nhs/operators.hpp"

#include "rng.hpp"
#include "opt.hpp"

#include <memory> // ugly stuff...
#include <PTAPI/ExecTime.hpp>


namespace MURSER {
/**
 *  Random Number Generator abstraction.
 */
typedef struct RNG : public hsched::RNG {
    uint32_t machine_qtt;
    uint32_t job_qtt;


    explicit RNG(uint32_t _seed, uint32_t _machine_qtt, uint32_t _job_qtt) : hsched::RNG(_seed)
    {
        machine_qtt = _machine_qtt;
        job_qtt     = _job_qtt;
    }


    /** Random machine ID. */
    inline MachineID machine(void)
    {
        return (MachineID) uint32() % machine_qtt;
    }

    /** Random job ID. */
    inline JobID job(void)
    {
        return uint32() % job_qtt;
    }
} RNG;


/** The repair's movement, with the values of `--repair-method`. */
enum struct RepairMethod {
    NONE    = 0,
    RANDOM  = 1,    /**< @ref BM_RandomTransfer. */
    BIASED  = 2,    /**< @ref BM_BiasedTransfer. */
};


/** Heuristics-related parameters. */
struct HeuristicsParameters {
    /** Greedy/Random constructive heuristic parameter. 10% by default. */
    double gr_alpha = 0.70;

    /** The constructive's own seed. If 0, it uses the replica's rng. */
    uint32_t construction_seed = 0u;

    /** If to toggle the replica construction method alternation scheme.
     *  False: completely random construction. */
    bool cs_alternate = true;

    /** Only if cs_alternate = true.
     *  If the construction of the first replica should be the greedy one. */
    bool cs_first_greedy = true;

    /** Biased repair weights. */
    BiasedRepairWeights biased_weights;

    /** The repair's movement. */
    RepairMethod repair_method = RepairMethod::RANDOM;

    /** NHS weights' rates (@ref NHS_Weights) and proposals between the sampler's refreshes. */
    double nhs_reward_best      = 0.20;
    double nhs_reward_improved  = 0.10;
    double nhs_reward_accepted  = 0.05;
    double nhs_penalty_rejected     = 0.02;
    double nhs_penalty_discarded    = 0.02;
    double nhs_penalty_no_move      = 0.02;
    uint32_t nhs_update_period  = 16u;

    /** Active structures, bit `i` for the `i`-th of @ref nhs_build_mvops. All of them by default. */
    uint32_t nhs_mask           = 0x1Fu;
};




/*
 *  hopt overloading...
 */

// type aliases...
using Constructive = hopt::Constructive<MURSER_Instance, Schedule, MURSER::RNG>;

template <typename... Types>
using WeightedConstructive = hopt::WeightedConstructive<MURSER_Instance, Schedule, MURSER::RNG, Types...>;


struct NonDeterministic_ConstructiveHeuristic : public MURSER::Constructive {
    MURSER::RNG & rng;
    explicit NonDeterministic_ConstructiveHeuristic(MURSER::RNG & rng_) : rng(rng_) { }
};





/*
 *
 *  Constructive heuristics
 *
 */

/**
 *  @brief      Greedy makespan heuristic: for every non-scheduled job, searches for the schedule option that have the
 *  least makespan on a given machine.
 *
 *
 *  @details    There are odds of the constructed solution to be invalid.
 *
 *              Spatial complexity:     \Theta(M + N)
 *              Temporal complexity:    \Theta(N * M)
 */
struct Constructive_GreedyMakespan : public Constructive {
    virtual Schedule construct(const MURSER_Instance & instance) override;
};


/**
 *  @brief  Constructs an initial solution at random, i.e., determine random sequences for each machine.
 */
struct Constructive_Random : public NonDeterministic_ConstructiveHeuristic {
    explicit Constructive_Random(MURSER::RNG & rng_) : NonDeterministic_ConstructiveHeuristic(rng_) { }

    virtual Schedule construct(const MURSER_Instance & instance) override;
};


/**
 *  @brief  Constructs an initial solution with a randomized greedy process.
 */
struct Constructive_GreedyRandom : public NonDeterministic_ConstructiveHeuristic {
    const double alpha = 0.0;


    explicit Constructive_GreedyRandom(MURSER::RNG & rng_, double alpha_) :
        NonDeterministic_ConstructiveHeuristic(rng_),
        alpha(alpha_)
    {

    }

    virtual Schedule construct(const MURSER_Instance & instance) override;
};





/*
 *
 *  @TODO became tightly coupled because of the neighborhood. sol.: strategy pattern.
 *
 */

enum struct ConstructionMethod {
    NONE,
    GREEDY,
    GREEDY_RANDOM,
    RANDOM,
};


/** A registry in the temporal replica run analysis. */
struct TrackRegistry {
    /** Solution's eval. */
    double      eval                    = 0.0;

    /** Solution's @ref ScheduleDecoder::objective, the score without the auxiliary term. */
    double      objective               = 0.0;
    Resource    resource_consumption    = 0u;
    Time        makespan                = 0u;
    uint32_t    transited               = 0u;

    /** Registered solution's @ref Schedule::source_replica. */
    uint32_t    source_replica          = UINT32_MAX;

    /** Replica's temperature when registered. Used on PT.   */
    double      temperature             = 0.0;
};



/**
 *  @brief      Per-replica state. Owned by a single replica, so nothing in here needs locking.
 */
typedef struct MURSER_ReplicaState {
    MURSER_ReplicaState(MURSER_ReplicaState &&) = default;

    /** Self's replica ID. */
    uint32_t replica_id = UINT32_MAX;

    /** Replica's RNG. */
    MURSER::RNG rng;

    MURSER::ScheduleDecoder decoder;

    /** Replica's neighborhood structures. They are bound to @ref rng, so the state must not move after constructed. */
    NHS_Set nhs;

    bool log_ = true;


    explicit MURSER_ReplicaState(uint32_t id_, MURSER::RNG rng_, const MURSER::ScheduleDecoder & decoder_, uint32_t nhs_mask_, bool track_ = false) :
        replica_id(id_), rng(rng_), decoder(decoder_), nhs(rng, nhs_build_mvops(rng, decoder, nhs_mask_))
    {
        stats.track_ = track_;
        stats.decoder_ = &decoder;

        if (track_) {
            // @TODO bound via problem's dimension?
            stats.registries.reserve(2000u);
        }
    }

    /** Replica execution state. */
    struct {
        /*
         *  Construction
         */

        /** Tracks which construction method was used. */
        ConstructionMethod construction_method  = ConstructionMethod::NONE;

        /** Time taken to construct. */
        uint64_t construction_elapsed_us        = 0llu;


        /*
         *  Repair
         */

        /** Tracks which repair method was used. */
        RepairMethod repair_method          = RepairMethod::NONE;

        /** How many repair fixes in the last construction call.
         *  If 0, then there was no repair. */
        uint64_t repairs_count              = 0llu;

        /** Time taken to repair. */
        uint64_t repair_elapsed_us          = 0llu;


        /*
         *  Local search
         */

        /** Total execution time after construction. */
        uint64_t total_elapsed_us                   = 0llu;


        /*
         *  Evolution of state
         */

        uint64_t current_index_     = 0llu;

        /** Index #0: construction; Index #1: after repair. After that, each new iteration registers a new value. */
        std::vector<TrackRegistry> registries;

        uint64_t registry_cooldown_ = 1u; // @TODO parametrize?
        uint64_t registry_count_    = 0u;

        /** If @ref registries are tracked at all. */
        bool track_                 = false;

        /** Replica's current temperature, as notified by the PTAPI. */
        double temperature_         = 0.0;

        /** The step's current solution (before its proposal), written over the step's registry if PT rejects the proposal. */
        TrackRegistry current_registry;

        /** The replica's own @ref decoder, for the registries' objective. */
        const MURSER::ScheduleDecoder * decoder_ = nullptr;

        inline void track(TrackRegistry && registry, bool forced = false) noexcept
        {
            ++ current_index_;

            if (! track_) {
                return;
            }

            if (((++ registry_count_) < registry_cooldown_) && (! forced)) {
                return;
            }

            registry_count_ = 0llu;
            registries.push_back(registry);
        }

        inline void track(const Schedule & schedule, bool transited = true, bool forced = false) noexcept
        {
            // only when tracked, to keep it off the hot path.
            const double objective = track_ ? decoder_->objective(schedule) : 0.0;

            track(TrackRegistry{
                .eval                   = schedule.evalSol,
                .objective              = objective,
                .resource_consumption   = schedule.resource_consumption,
                .makespan               = schedule.makespan,
                .transited              = transited,
                .source_replica         = schedule.source_replica,
                .temperature            = temperature_,
            }, forced);
        }



        MURSER::Schedule after_construction;
        MURSER::Schedule after_repair;
        MURSER::Schedule best_schedule;

        uint64_t best_index_ = 0llu;

        /** When @ref best_schedule was found, since the run's start (@ref MURSER_Problem::start_clock) [us]. */
        uint64_t best_elapsed_us_ = 0llu;
    } stats;

    /** Constructs a new solution. */
    Schedule construct(const MURSER::Instance &, const MURSER::HeuristicsParameters &);

    /** Repairs a solution. Returns whether succeeded. */
    bool repair(const MURSER::Instance & instance, const MURSER::HeuristicsParameters &, MURSER::Schedule & schedule);

    /** A random neighbor of `solution` through structure `structure_index`. If it's invalid and `discard`, `solution` itself. */
    Schedule neighbor(const MURSER::Schedule & solution, uint32_t structure_index, bool discard = false);
} ReplicaState;


// BS so that @ref warm_up can be befriended. Defined in <solver.hpp>.
struct ExecutionContext;
struct PT_WarmUpParameters;
struct PT_WarmUpResult;
class MURSER_Problem;

/**
 *  @brief Computes the PT's temperatures from the instance.
 *  Defined in <warm-up.cpp>.
 */
PT_WarmUpResult warm_up(MURSER_Problem & problem, PT_WarmUpParameters, const ExecutionContext &);


typedef struct MURSER_ProblemParameters {
    bool log                    = false;
    bool throw_on_failed_repair = true;
    bool repair                 = true;
    bool discard                = true;
    uint32_t seed               = 78u;
    HeuristicsParameters heuristics;

    // resource penalty, in greedy makespans per unit of budget ratio exceeded.
    double resc_penalty_weight  = 1.0;

    // auxiliary term on the evaluation, its weight and LSE's sharpness.
    EvalAux eval_aux            = EVAL_AUX_NONE;
    double eval_weight          = 0.0;
    double eval_lse_beta        = 1.0;


} ProblemParameters;


/**
 *  @brief      Represents the MURSER problem, based on the @ref Schedule.
 */
typedef class MURSER_Problem : public PTAPI::Problem<Schedule> {
private:
    /** The problem's input data. */
    MURSER::MURSER_Instance instance;

    /** Parameter flags and other weights... */
    MURSER::ProblemParameters param;

    /** Problem's RNG. @ref stats may have RNG on their own, but they are derived from this one. */
    MURSER::RNG rng;

    /** One state per replica. Built by @ref init_replicas. */
    std::vector<MURSER::ReplicaState> states;

    /** For internal representation. */
    char string_buffer[4096];

    /** Random selector for the repairing method. @TODO */
    //hsched::WeightedRandomIndex<float, uint32_t> repair_decision;

    /** The run's clock. The replicas' best times are taken from it. */
    PTAPI::ExecTime clock_;

    bool log_ = false;


public:
    /*
     *  Canonical
     */

    MURSER_Problem(MURSER::ProblemParameters);
    virtual ~MURSER_Problem(void) = default;

    /*
     *  Getters
     */

    [[nodiscard]] inline const MURSER::Instance &   get_instance(void) const noexcept { return instance; };
    [[nodiscard]] inline MURSER::RNG &              get_rng(void) noexcept { return rng; }
    [[nodiscard]] inline ProblemParameters          get_parameters(void) noexcept { return param; }

    /*
     *  Instance
     */

    /** Loads a MURSER instance from a filedata. */
    void load_instance(std::string & instance_filename);


    /*
     *  Replicas
     */

    /**
     *  @brief      (Re)builds @ref states with `replica_count` replicas.
     *  @details    Each replica's RNG seed is derived pseudo-randomly from the problem's seed, so the whole
     *              set is reproducible from it. Must be called after @ref load_instance.
     *  @param      track   If the replicas register their evolution (@ref TrackRegistry).
     */
    void init_replicas(uint32_t replica_count = 1u, bool track = false);

    /** Restarts the run's clock, right before the method starts. */
    inline void start_clock(void) noexcept { clock_ = PTAPI::ExecTime(); }

    [[nodiscard]] inline uint32_t       get_replica_count(void) const noexcept { return (uint32_t) states.size(); }
    [[nodiscard]] inline ReplicaState & get_replica_state(uint32_t replica_index) { return states.at(replica_index); }
    [[nodiscard]] inline const ReplicaState & get_replica_state(uint32_t replica_index) const { return states.at(replica_index); }


    /*
     *  Overrides
     */

    /** Constructing. */
    virtual Schedule construction(uint32_t replica_id) override;

    /** Deriving. */
    virtual Schedule neighbor(const Schedule & sol, uint32_t replica_id) override;

    /** Metropolis alg. rejections. */
    virtual void inform_rejected(uint32_t replica_id, const Schedule & rejected_solution) override;

    /** Replica temperature. */
    inline virtual void inform_temperature(uint32_t replica_id, double temperature) override
    {
        states.at(replica_id).stats.temperature_ = temperature;
    }

    /** For compatibility with the PTAPI... */
    inline virtual double uniform(uint32_t replica_id) override
    {
        return states[replica_id].rng.uniform();
    }

    inline virtual double evaluate(const Schedule & sol) noexcept override
    {   // Trivially, just need to retrieve the solution's `evalSol` value.
        // And that's because we update it directly whenever it is modified.
        return sol.evalSol;
    }


    friend PT_WarmUpResult MURSER::warm_up(MURSER_Problem &, PT_WarmUpParameters, const ExecutionContext &);
} Problem;

}
