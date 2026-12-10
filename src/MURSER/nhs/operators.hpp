/** @file       <MURSER/nhs/operators.hpp>
 *  @brief		MURSER's neighborhood structures, the movement operators.
 *  @date       October 2026.
 *  @author     @HexagonalUniverse
 **/

#pragma once

#include "nhs.hpp"
#include "../decoder.hpp"

#include <istream>
#include <memory>
#include <vector>
#include <cmath>
#include <numeric>
#include <algorithm>


#if defined(MURSER_DEBUG_RUN)

#define SDL_ASSERT_LEVEL                2
#include <SDL3/SDL_assert.h>
#define hlog_assert(EXPRESSION__)       SDL_assert(EXPRESSION__)
//#include <assert.h>
//#define hlog_assert(EXPRESSION__)    assert(EXPRESSION__)

/** To register repair runtime. */
#define REGISTER_REPAIR     true


#else

#define REGISTER_REPAIR     false
#define hlog_assert(EXPRESSION__)    (void) (EXPRESSION__);


#endif


namespace MURSER {


/*
 *
 *  Movements
 *
 */

/**
 *  Random movement based on selecting 2 machines and 2 indices in the respective machines.
 *  Decision pipeline:
 *      - first machine,
 *      - second machine,
 *      - first index,
 *      - second index.
 */
struct RandomMovement1 : public MURSER::NonDeterministic_NHS {
    explicit RandomMovement1(MURSER::RNG & rng_, const MURSER::ScheduleDecoder & decoder_) :
        MURSER::NonDeterministic_NHS(rng_), decoder(decoder_) { }

    const MURSER::ScheduleDecoder decoder;

    virtual bool transit(MURSER::Schedule & schedule) override;
    virtual bool preprocess(const MURSER::Schedule & schedule) { (void) schedule; return true; }

    /**
     *  The specific movement in the solution must be specified; therefore, abstract.
     */
    virtual bool move(
        MURSER::Schedule & schedule,
        const MURSER::MachineProperties & machine_1,
        const MURSER::MachineProperties & machine_2,
        uint32_t job_index_1,
        uint32_t job_index_2) = 0;

private:
    virtual const MURSER::MachineProperties &   sample_machine(const MURSER::Schedule &, bool first);
    virtual uint32_t                            sample_job_index(const MURSER::Schedule &, const MURSER::MachineProperties & machine, bool first);

};

/**
 *  Swaps two jobs on two different machines. Totally random.
 */
struct RandomSwap : public virtual MURSER::RandomMovement1 {
    explicit RandomSwap(MURSER::RNG & rng_, const MURSER::ScheduleDecoder & decoder_) : MURSER::RandomMovement1(rng_, decoder_) { }
    virtual bool move(MURSER::Schedule & schedule, const MURSER::MachineProperties & machine_1, const MURSER::MachineProperties & machine_2, uint32_t job_index_1, uint32_t job_index_2) override;
};

/**
 *  Transfer one job from a machine to another. Totally random.
 */
struct RandomTransfer : public virtual MURSER::RandomMovement1 {
    explicit RandomTransfer(MURSER::RNG & rng_, const MURSER::ScheduleDecoder & decoder_) : MURSER::RandomMovement1(rng_, decoder_) { }
    virtual bool move(MURSER::Schedule & schedule, const MURSER::MachineProperties & machine_1, const MURSER::MachineProperties & machine_2, uint32_t job_index_1, uint32_t job_index_2) override;
};

/**
 *  'Ranked Completion Time' Random movement. Abbreviated for practicality.
 *  A random move in which the machines are chosen via a ranking of them.
 *  More specifically, the selection bases on the completion time of the machines.
 *  [...]
 */
struct RCT : public virtual MURSER::RandomMovement1 {
    explicit RCT(MURSER::RNG & rng_, const MURSER::ScheduleDecoder & decoder_) : MURSER::RandomMovement1(rng_, decoder_) { }
    virtual bool preprocess(const MURSER::Schedule & schedule) override;
    virtual const MURSER::MachineProperties &   sample_machine(const MURSER::Schedule &, bool first) override;

    /** Geometric-distribution's success probability, `p` parameter. */
    double gd_p = 0.5;

    /** Consider this much % of the worse machines to choose from. */
    double candidate_ratio = 0.3;


private:
    /** How many machines in the candidate list. Derived from @ref candidate_ratio. */
    uint32_t machine_qtt = 0u;

    /** Contains the permutation used for the IDs.
     *  The candidate list corresponds to the @ref machine_qtt first elements in the array.
     */
    std::vector<MachineID> machine_ids;

    /** @ref machine_ids respective completion times.*/
    std::vector<uint32_t> cts;

    /** */
    std::vector<double> machines1_rank;

    /** ... */
    hsched::WeightedRandomIndex<double, uint32_t> machine1_decision;


    bool loaded_instance = false;
    void load(const MURSER::Instance & instance)
    {
        // How many machines in the candidate list.
        // At least one, case in which it is exactly considering the bottleneck machine.
        machine_qtt = std::max(1u, (uint32_t) std::ceil(candidate_ratio * (double) instance.machine_qtt));

        const bool log_ = false;
        murser_log(DEBUG, "Ranked Swap: " HLOG_FMT_UINT " worse machines", machine_qtt);


        machine_ids.resize(instance.machine_qtt);
        std::iota(machine_ids.begin(), machine_ids.end(), 0u);

        cts.resize(instance.machine_qtt);
        cts.assign(instance.machine_qtt, 0u);

        machines1_rank.resize(instance.machine_qtt);
        machines1_rank.assign(instance.machine_qtt, 0.0);

        loaded_instance = true;
    }

};


struct RCT_Swap : public MURSER::RCT, public MURSER::RandomSwap {
    explicit RCT_Swap(MURSER::RNG & rng_, const MURSER::ScheduleDecoder & decoder_) :
        MURSER::RandomMovement1(rng_, decoder_), MURSER::RCT(rng_, decoder_), RandomSwap(rng_, decoder_) { }
};


struct RCT_Transfer : public MURSER::RCT, public MURSER::RandomTransfer {
    explicit RCT_Transfer(MURSER::RNG & rng_, const MURSER::ScheduleDecoder & decoder_) :
        MURSER::RandomMovement1(rng_, decoder_), MURSER::RCT(rng_, decoder_), RandomTransfer(rng_, decoder_) { }
};


struct Critical_BestInsertion {

};


struct RCT_Bothways {

};


struct ResourceTransfer {

};



/*
 *  'Better machines' framework: support
 */

/**
 *  The repairing transfer move.
 */
struct RepairMove {
    JobID       job_id      = NULL_JOB;
    MachineID   machine_id  = NULL_MACHINE;
    uint32_t    position    = UINT_MAX; // The new index position for the job on the machine sequence.
};


/**
 *  'Better machines' repair framework: control structure.
 */
struct BM_RepairControl {
    // Maps the job back to its machine.
    // @TODO at this point, using hvec ECS vector can be more straightforward. To ponder.
    std::vector<MachineID>  inverse_sequences;
    std::vector<uint32_t>   inverse_indexes;

    // Set of machines that consume fewer resource than the machine on which the job is processed.
    std::vector<std::vector<MachineID>> better_machines;

    /** Empty, sized by @ref build. */
    BM_RepairControl(void) = default;

    explicit BM_RepairControl(const MURSER_Instance & instance) :
        inverse_sequences(instance.job_qtt, 0u),
        inverse_indexes(instance.job_qtt, 0u),
        better_machines(instance.job_qtt, std::vector<MachineID>())
    {

    }

    /** Full build, from scratch. T \in O(n * m). */
    void build(const Schedule & solution, const MURSER_Instance & instance);

    /**
     *  @brief      Delta build. After `job_id` was transferred from `from_machine` to `to_machine` (already committed
     *              on `solution`), updates only what changed.
     *  @details    Re-indexes only the two touched machines and recomputes only `job_id`'s better machines.
     *              T \in O(|seq(from)| + |seq(to)| + m).
     */
    void update(const Schedule & solution, const MURSER_Instance & instance,
                JobID job_id, MachineID from_machine, MachineID to_machine);
};


/** Combining scores into a single value. */
enum struct Combination {
    Arithmetic,
    Geometric,
};


struct BiasedRepairWeights {
    using Float = double;

    struct {
        Combination combination = Combination::Arithmetic;

        // W for weights...
        Float w_option      = Float(1);
        Float w_execution   = Float(1);
        Float w_resource    = Float(1);
    } job_selection;


    struct {
        Combination combination = Combination::Arithmetic;

        Float w_execution   = Float(1);
        Float w_resource    = Float(1);
        Float w_workload    = Float(1);
        Float w_density     = Float(1);
        Float w_span        = Float(1);
        Float w_load        = Float(1);
    } machine_selection;


    struct {
        Combination combination = Combination::Arithmetic;

        Float w_release             = Float(1);
        Float w_start               = Float(1);
        Float w_idle_occupation     = Float(1);
        Float w_insertion_idle      = Float(1);
        Float w_insert              = Float(1);
    } index_selection;


    void read(std::istream & stream);
};


/*
 *  'Better machines' framework
 */

/**
 *  Transfers a job onto one of its 'better machines', those on which it consumes fewer resources.
 *  The repair (@ref repair_with_better_machines) applies it until the solution is viable.
 *  Decision pipeline:
 *      - job,
 *      - machine, among the job's better machines,
 *      - index on that machine.
 *  Defined in <bm.cpp>.
 */
struct BM_Movement : public MURSER::NonDeterministic_NHS {
    explicit BM_Movement(MURSER::RNG & rng_, const MURSER::ScheduleDecoder & decoder_) :
        MURSER::NonDeterministic_NHS(rng_), decoder(decoder_) { }

    const MURSER::ScheduleDecoder decoder;

    /** Control structure over the current solution. Sized on build. */
    BM_RepairControl control;

    /** Builds @ref control from `schedule`, then selects and commits a single move. */
    virtual bool transit(MURSER::Schedule & schedule) override;

    /**
     *  @brief  Selects a repairing move over @ref control. By default, the decision pipeline.
     *  @returns Whether there's a move. In other words, false if to stop the repair loop.
     */
    virtual bool select(
        const MURSER::Schedule & solution,
        const MURSER::Instance & instance,
        RepairMove & move);

    /** Commits `move` on `solution` and delta-updates @ref control. Returns the job's original machine. */
    MachineID commit(
        const MURSER::Instance & instance,
        const RepairMove & move,
        MURSER::Schedule & solution);


    // the pipeline. none by default.
    virtual JobID       sample_job(const MURSER::Schedule &, const MURSER::Instance &) { return NULL_JOB; }
    virtual MachineID   sample_machine(const MURSER::Schedule &, const MURSER::Instance &, JobID) { return NULL_MACHINE; }
    virtual uint32_t    sample_index(const MURSER::Schedule &, const MURSER::Instance &, JobID, MachineID) { return 0u; }
};


/**
 *  Random job with better machines, a random one of them and a random position.
 */
struct BM_RandomTransfer : public MURSER::BM_Movement {
    explicit BM_RandomTransfer(MURSER::RNG & rng_, const MURSER::ScheduleDecoder & decoder_) : MURSER::BM_Movement(rng_, decoder_) { }

    virtual JobID       sample_job(const MURSER::Schedule &, const MURSER::Instance &) override;
    virtual MachineID   sample_machine(const MURSER::Schedule &, const MURSER::Instance &, JobID) override;
    virtual uint32_t    sample_index(const MURSER::Schedule &, const MURSER::Instance &, JobID, MachineID) override;

private:
    /** Job permutation, reshuffled on each sample and built lazily. */
    std::vector<JobID> jobs;
};


/**
 *  Biased random pipeline. Each decision samples by scores from @ref BiasedRepairWeights.
 *  Defined in <bm-biased.cpp>.
 */
struct BM_BiasedTransfer : public MURSER::BM_Movement {
    using Float = double;

    explicit BM_BiasedTransfer(MURSER::RNG & rng_, const MURSER::ScheduleDecoder & decoder_, const BiasedRepairWeights & weights_);

    virtual bool select(const MURSER::Schedule &, const MURSER::Instance &, RepairMove &) override;

    virtual JobID       sample_job(const MURSER::Schedule &, const MURSER::Instance &) override;
    virtual MachineID   sample_machine(const MURSER::Schedule &, const MURSER::Instance &, JobID) override;
    virtual uint32_t    sample_index(const MURSER::Schedule &, const MURSER::Instance &, JobID, MachineID) override;

    BiasedRepairWeights weights;


private:
    std::vector<JobID> jobs;

    // Scores buffers...
    std::vector<Float> jobs_score;
    std::vector<Float> machines_score;
    std::vector<Float> indices_score;

    // Random experiments...
    hsched::WeightedRandomIndex<Float, uint32_t> job_decision;
    hsched::WeightedRandomIndex<Float, uint32_t> machine_decision;
    hsched::WeightedRandomIndex<Float, uint32_t> index_decision;

    // Repetition control.
    JobID last_chosen_job = NULL_JOB;
    MachineID last_chosen_machine = NULL_MACHINE;

    // Related to the metrics...
    Float time_scale = 1.0;
    static constexpr Float eps = Float(0.01);

    bool loaded_instance = false;
    void load(const MURSER::Instance & instance);
};


/**
 *  @brief  Repair the solution based on the 'better machines' approach.
 *  @param instance         The instance.
 *  @param repairs_max      At most, how many repairs operations to perform.
 *  @param solution         The solution to be repaired.
 *  @param movement         The repairing movement, applied until viable.
 *                          Better to be instanced elsewhere so RNG & stuff are opaque on initialization...
 *  @returns                Number of repair operations.
 */
HSCHED_INTERNAL [[nodiscard]] uint32_t
repair_with_better_machines(const MURSER::Instance & instance, uint32_t repairs_max, bool debug_, struct BM_Movement & movement, MURSER::Schedule & solution);





/*
 *
 *  Set
 *
 */

/** The set of movement operators, only those whose bit is on in `mask`, in order. */
std::vector<std::unique_ptr<NeighborhoodStructure>> nhs_build_mvops(MURSER::RNG & rng, const MURSER::ScheduleDecoder & decoder, uint32_t mask);

}
