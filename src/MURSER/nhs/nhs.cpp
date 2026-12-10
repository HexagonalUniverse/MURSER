/**
 *  @file       <MURSER/nhs/nhs.cpp>
 *  @brief      Neighborhood structures' set (@ref NHS_Set) and adaptive weights (@ref NHS_Weights).
 *  @date       October 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 40, 130, 120 }
#define HLOG_MODULE_NAME    "NHS"
#include "../murser-problem.hpp"
using namespace MURSER;


MURSER::NHS_Weights::NHS_Weights(uint32_t structure_qtt_) :
    structure_qtt(structure_qtt_),
    probabilities(structure_qtt, 1.0 / (double) std::max(1u, structure_qtt)),
    decision({ 1.0 })
{
    if (structure_qtt == 0u) {
        // nothing to sample from.
        throw hlog::exception("No neighborhood structures.");
    }

    decision.set(probabilities.begin(), probabilities.end());
}


uint32_t MURSER::NHS_Weights::sample(MURSER::RNG & rng)
{
    apply_last_outcome_();

    last_index      = decision(rng);
    last_outcome    = NHS_Outcome::REJECTED;
    return last_index;
}


void MURSER::NHS_Weights::apply_last_outcome_(void)
{
    if (last_index == UINT32_MAX) {
        // nothing sampled yet.
        return;
    }

    double a = 0.0; // reward.
    double b = 0.0; // penalty.

    switch (last_outcome) {
    case NHS_Outcome::BEST:         a = reward_best;        break;
    case NHS_Outcome::IMPROVED:     a = reward_improved;    break;
    case NHS_Outcome::ACCEPTED:     a = reward_accepted;    break;
    case NHS_Outcome::DISCARDED:    b = penalty_discarded;  break;
    case NHS_Outcome::NO_MOVE:      b = penalty_no_move;    break;
    case NHS_Outcome::REJECTED:
    default:                        b = penalty_rejected;   break;
    }

    const uint32_t r = (uint32_t) probabilities.size();

    for (uint32_t index = 0u; index < r; ++ index) {
        double & p = probabilities[index];

        if (a > 0.0) {
            // reward, towards the chosen one.
            p = (index == last_index) ? (p + a * (1.0 - p)) : (p * (1.0 - a));

        } else if (r > 1u) {
            // penalty, away from the chosen one and evenly to the others.
            p = (index == last_index) ? (p * (1.0 - b)) : ((b / (double) (r - 1u)) + p * (1.0 - b));
        }
    }

    last_index = UINT32_MAX;

    if ((++ calls) >= update_period) {
        calls = 0u;
        decision.set(probabilities.begin(), probabilities.end());
    }



    if (0) {
        const bool log_ = true;
        murser_log(TRACE, "probabilities: < " HLOG_FMT_DOUBLE ", " HLOG_FMT_DOUBLE ", " HLOG_FMT_DOUBLE ", " HLOG_FMT_DOUBLE ", " HLOG_FMT_DOUBLE ", " HLOG_FMT_DOUBLE " >",
            probabilities.at(0), probabilities.at(1), probabilities.at(2), probabilities.at(3), probabilities.at(4), probabilities.at(5));
    }
}





/*
 *
 *  Set
 *
 */

MURSER::NHS_Set::NHS_Set(MURSER::RNG & rng_, std::vector<std::unique_ptr<NeighborhoodStructure>> && structures_) :
    rng(rng_),
    structures(std::move(structures_)),
    weights((uint32_t) structures.size()),
    structure_stats(structures.size())
{

}


uint32_t MURSER::NHS_Set::sample(void)
{
    return weights.sample(rng);
}


bool MURSER::NHS_Set::transit(uint32_t index, MURSER::Schedule & schedule)
{
    last_index = index;
    ++ structure_stats.at(index).calls;

    return structures.at(index)->transit(schedule);
}


void MURSER::NHS_Set::inform(NHS_Outcome outcome)
{
    weights.inform(outcome);

    if (last_index == UINT32_MAX) {
        // nothing transited yet.
        return;
    }

    NHS_Stats & stats = structure_stats[last_index];

    switch (outcome) {
    case NHS_Outcome::REJECTED:     ++ stats.discarded_neighbors_pt;    break;
    case NHS_Outcome::DISCARDED:    ++ stats.discarded_neighbors;       break;
    case NHS_Outcome::NO_MOVE:      ++ stats.no_move;                   break;
    case NHS_Outcome::BEST:
    case NHS_Outcome::IMPROVED:
    case NHS_Outcome::ACCEPTED:
    default:                                                            break;
    }
}


void MURSER::NHS_Set::inform_delta(const MURSER::Schedule & parent, const MURSER::Schedule & moved)
{
    if (last_index == UINT32_MAX) {
        return;
    }

    NHS_Stats & stats = structure_stats[last_index];

    stats.flat_makespan     += (moved.makespan == parent.makespan) ? 1u : 0u;
    // exactly the same, when neither is below the other.
    stats.flat_eval         += ((! (moved.evalSol < parent.evalSol)) && (! (parent.evalSol < moved.evalSol))) ? 1u : 0u;
    stats.improved_makespan += (moved.makespan < parent.makespan) ? 1u : 0u;
    stats.improved_eval     += (moved.evalSol < parent.evalSol) ? 1u : 0u;
}
