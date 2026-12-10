/** @file       <MURSER/nhs/nhs.hpp>
 *  @brief		MURSER's neighborhood structures management, with their adaptive weights and their set.
 *  @details    Independent of the specific structures (<operators.hpp>). Defined in <nhs.cpp>.
 *  @date       October 2026.
 *  @author     @HexagonalUniverse
 **/


#pragma once

#include "../murser.hpp"

#include "../rng.hpp"
#include "../opt.hpp"

#include <memory>
#include <vector>


namespace MURSER {

// Defined in <murser-problem.hpp>.
// Only referenced in here.
struct RNG;


using NeighborhoodStructure = hopt::NeighborhoodStructure<MURSER::Schedule>;
using NonDeterministic_NHS  = hopt::NonDeterministic_NHS<MURSER::Schedule, MURSER::RNG>;





/*
 *
 *  Management
 *
 */

/**
 *  @brief  Neighborhood structures statistics.
 */
struct NHS_Stats {
    /** Tracks how many times @ref neighbor() was called for this type. */
    uint64_t calls                      = 0llu;

    /** Discarded solutions by @ref neighbor(): they were inviable solutions. */
    uint64_t discarded_neighbors        = 0llu;

    /** Discarded solutions by PT's Metropolis alg. */
    uint64_t discarded_neighbors_pt     = 0llu;

    /** Tracks how many times transit() was skipped (because of the machines didn't have any jobs or etc.) */
    uint64_t no_move                    = 0llu;

    /*  Landscape counts, over the moves made (calls - no_move) and against their parent. */

    /** Same makespan. */
    uint64_t flat_makespan              = 0llu;

    /** Same evaluation. */
    uint64_t flat_eval                  = 0llu;

    /** Lower makespan. */
    uint64_t improved_makespan          = 0llu;

    /** Lower evaluation. */
    uint64_t improved_eval              = 0llu;
};


/** Outcome of a neighborhood structure's proposal. */
enum struct NHS_Outcome {
    /** Better than the replica's best. */
    BEST,

    /** Better than its parent. */
    IMPROVED,

    /** Not better, but accepted by PT. */
    ACCEPTED,

    /** Rejected by PT. */
    REJECTED,

    /** Inviable neighbor, discarded. */
    DISCARDED,

    /** The structure didn't move. */
    NO_MOVE,
};


/**
 *  @brief      Adaptive selection of the neighborhood structures. Owned by a single replica, so it needs no locking.
 *  @details    Learning automata with linear reward-penalty. The probabilities are updated on every proposal, and the
 *              sampler takes them every @ref update_period proposals.
 *
 *              The outcome of a proposal is only known after the acceptance test, so it is applied on the next
 *              @ref sample. Per proposal:
 *                  index = weights(rng);                       // applies the last outcome, then samples
 *                  weights.inform(outcome);                    // in neighbor(), as if accepted
 *                  weights.inform(NHS_Outcome::REJECTED);      // in inform_rejected(), overrides it
 */
struct NHS_Weights {
    /** Proposals between the sampler's refreshes. */
    uint32_t update_period = 16u;

    uint32_t structure_qtt = 1u;

    /** Linear reward-penalty rates. Rewards on BEST, IMPROVED and ACCEPTED, penalties on REJECTED, DISCARDED and NO_MOVE. */
    double reward_best          = 0.20;
    double reward_improved      = 0.10;
    double reward_accepted      = 0.05;
    double penalty_rejected     = 0.02;
    double penalty_discarded    = 0.02;
    double penalty_no_move      = 0.02;

    /** Starts uniform, 1 / `structure_qtt` each. */
    explicit NHS_Weights(uint32_t structure_qtt_ = 1u);

    /** Applies the last proposal's outcome, then samples the next structure. */
    uint32_t sample(MURSER::RNG & rng);

    /** The last sampled structure's outcome. The last call before the next @ref sample holds. */
    inline void inform(NHS_Outcome outcome) noexcept { last_outcome = outcome; }


    inline uint32_t operator()(MURSER::RNG & rng) { return sample(rng); }
    [[nodiscard]] inline const std::vector<double> & get_probabilities(void) const noexcept { return probabilities; }


private:
    /** Current probabilities, summing to 1. */
    std::vector<double> probabilities;

    uint32_t calls = 0u;

    /** Samples from a snapshot of @ref probabilities, refreshed every @ref update_period. */
    hsched::WeightedRandomIndex<double, uint32_t> decision;

    uint32_t    last_index      = UINT32_MAX;
    NHS_Outcome last_outcome    = NHS_Outcome::REJECTED;

    void apply_last_outcome_(void);
};


/**
 *  @brief      A replica's neighborhood structures. Owns them, their weights and their stats.
 *  @details    The structures hold a reference to the given RNG, so it must outlive the set and not move.
 *
 *              Per proposal:
 *                  index = nhs.sample();                       // applies the last outcome, then samples
 *                  nhs.transit(index, schedule);
 *                  nhs.inform(outcome);                        // in neighbor(), as if accepted
 *                  nhs.inform(NHS_Outcome::REJECTED);          // in inform_rejected(), overrides it
 */
struct NHS_Set {
    /** Takes the structures, bound to `rng_`. The weights start uniform. */
    explicit NHS_Set(MURSER::RNG & rng_, std::vector<std::unique_ptr<NeighborhoodStructure>> && structures_);

    /** Applies the last outcome, then samples a structure by the weights. */
    uint32_t sample(void);

    /** Applies structure `index` on `schedule`. Returns whether it moved. */
    bool transit(uint32_t index, MURSER::Schedule & schedule);

    /** Outcome of the last transit. */
    void inform(NHS_Outcome outcome);

    /** Counts the last transit's move against its parent, in the landscape counts of @ref NHS_Stats. */
    void inform_delta(const MURSER::Schedule & parent, const MURSER::Schedule & moved);


    [[nodiscard]] inline const std::vector<NHS_Stats> & get_stats(void) const noexcept { return structure_stats; }
    [[nodiscard]] inline const NHS_Weights &            get_weights(void) const noexcept { return weights; }
    [[nodiscard]] inline NHS_Weights &                  get_weights(void) noexcept { return weights; }


private:
    MURSER::RNG & rng;

    /** The structures, bound to @ref rng. Index-aligned with @ref weights and @ref structure_stats. */
    std::vector<std::unique_ptr<NeighborhoodStructure>> structures;

    NHS_Weights weights;

    std::vector<NHS_Stats> structure_stats;

    /** Last transited structure. */
    uint32_t last_index = UINT32_MAX;
};

}
