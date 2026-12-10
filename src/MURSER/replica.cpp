/**
 *  @file       <MURSER/replica.cpp>
 *  @brief      Replica state, with construction, repair, neighbor and tracking.
 *  @date       October 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 40, 120, 150 }
#define HLOG_MODULE_NAME    "Replica"
#include <PTAPI/ExecTime.hpp>

#include "murser-problem.hpp"
using namespace MURSER;

#include <stdio.h>
#include <memory>


#define REPLICA_FMT     "(R" HLOG_FMT_UID ")"



/*
 *
 *  Construction
 *
 */

MURSER::Schedule MURSER::ReplicaState::construct(const MURSER::Instance & instance, const MURSER::HeuristicsParameters & param)
{
    std::unique_ptr<MURSER::Constructive> constructive = nullptr;
    const char * method_name = "(None)"; (void) method_name;
    ConstructionMethod method = ConstructionMethod::NONE;

    // construction on its own seed, if given. the repair keeps the replica's.
    MURSER::RNG construction_rng(param.construction_seed, instance.machine_qtt, instance.job_qtt);
    MURSER::RNG & cs_rng = (param.construction_seed != 0u) ? construction_rng : rng;

    //  Deciding the construction method.
    if (param.cs_alternate && param.cs_first_greedy && (replica_id == 0u)) {
        // First replica is always greedy.
        constructive    = std::make_unique<MURSER::Constructive_GreedyMakespan>();
        method_name     = "Greedy";
        method          = ConstructionMethod::GREEDY;
    }

    else if (param.cs_alternate && ((replica_id % 2u) == 0u)) {
        //  Even replicas are constructed with semi-random approach.
        constructive    = std::make_unique<MURSER::Constructive_GreedyRandom>(cs_rng, param.gr_alpha);
        method_name     = "Greedy/Random";
        method          = ConstructionMethod::GREEDY_RANDOM;

    } else {
        //  Odd replicas are completely randomized
        constructive    = std::make_unique<MURSER::Constructive_Random>(cs_rng);
        method_name     = "Random";
        method          = ConstructionMethod::RANDOM;
    }

    murser_log(DEBUG, REPLICA_FMT " " HLOG_FMT_STRING2 " constructor.", (size_t) replica_id, method_name);


    PTAPI::ExecTime exec_time;

    // Constructing the solution...
    Schedule schedule = constructive->construct(instance);
    schedule.source_replica = replica_id;

    const uint64_t elapsed_us = exec_time.get_time_us();
    murser_log(DEBUG, REPLICA_FMT " Construction took: " HLOG_FMT_UINT64 " [us]", (size_t) replica_id, elapsed_us);


    // Gathering stats.
    stats.construction_method       = method;
    stats.construction_elapsed_us   = elapsed_us;
    stats.after_construction        = schedule;
    stats.track(schedule, true, true);

    return schedule;
}



/*
 *
 *  Repair
 *
 */

static inline const char * repair_method_name_(const RepairMethod method)
{
    switch (method) {
    case RepairMethod::RANDOM:  return "Random";
    case RepairMethod::BIASED:  return "Biased";
    case RepairMethod::NONE:
    default:                    break;
    }

    return "(None)";
}


bool MURSER::ReplicaState::repair(const MURSER::Instance & instance, const MURSER::HeuristicsParameters & param, MURSER::Schedule & schedule)
{
    auto & biased_repair_weights = param.biased_weights;

    // As many repairs attempt as possible...
    const RepairMethod method = param.repair_method;

    murser_log(DEBUG, REPLICA_FMT " Repair method: " HLOG_FMT_STRING2, (size_t) replica_id, repair_method_name_(method));

#if defined(MURSER_DEBUG_RUN)
    {
        char filepath_[256] = { 0 };
        snprintf(filepath_, sizeof(filepath_), "data/synthetic/RUN-%u-PRE.svg", replica_id);
        schedule.write_gantt_svg(instance, filepath_);
    }
#endif


    // Fixed with a large number to guarantee it will repair what it can on the solution...
    const uint32_t repairs_max = UINT32_MAX;
    uint32_t repairs_count = 0u;

    PTAPI::ExecTime exec_time;

    switch (method) {
    case RepairMethod::RANDOM: {
        MURSER::BM_RandomTransfer movement(rng, decoder);
        repairs_count = repair_with_better_machines(instance, repairs_max, log_, movement, schedule);
        break;
    }

    case RepairMethod::BIASED: {
        MURSER::BM_BiasedTransfer movement(rng, decoder, biased_repair_weights);
        repairs_count = repair_with_better_machines(instance, repairs_max, log_, movement, schedule);
        break;
    }

    case RepairMethod::NONE:
    default:
        break;
    }


    const uint64_t elapsed_us = exec_time.get_time_us(); (void) elapsed_us;
    murser_log(DEBUG, REPLICA_FMT " Repair took: " HLOG_FMT_UINT " [u.], " HLOG_FMT_UINT64 " [us]", (size_t) replica_id, stats.repairs_count, elapsed_us);


#if defined(MURSER_DEBUG_RUN)
    {
        char filepath_[256] = { 0 };
        snprintf(filepath_, sizeof(filepath_), "data/synthetic/RUN-%u-POST.svg", replica_id);
        schedule.write_gantt_svg(instance, filepath_);
    }
#endif


    // Gathering stats.
    stats.repair_method     = method;
    stats.repairs_count     = repairs_count;
    stats.repair_elapsed_us = elapsed_us;
    stats.after_repair      = schedule;
    stats.track(schedule, repairs_count > 0u, true);

    return schedule.is_valid();
}



/*
 *
 *  Neighbor
 *
 */

Schedule MURSER::ReplicaState::neighbor(const Schedule & solution, uint32_t structure_index, const bool discard)
{
    //  Pipeline: search a new solution and then validate it.

    // copying then transit from it...
    Schedule new_solution = solution;
    const bool transited = nhs.transit(structure_index, new_solution);
    const bool is_invalid = ! new_solution.is_valid();

    if (transited) {
        nhs.inform_delta(solution, new_solution);
    }


    if (is_invalid) {
        //murser_log(WARNING, "Invalid solution! " HLOG_FMT_DOUBLE ".", new_solution.evalSol);
    }


    // Invalid neighbors are discarded.
    // don't know if we should repair here... seems to costly to be in this hot path of the code.
    if (discard && is_invalid) {
        stats.track(solution, false, false);
        nhs.inform(NHS_Outcome::DISCARDED);
        return solution;
    }



    // as if accepted. PT's rejection overrides it (@ref Problem::inform_rejected).
    if (! transited) {
        nhs.inform(NHS_Outcome::NO_MOVE);

    } else if (new_solution < stats.best_schedule) {
        nhs.inform(NHS_Outcome::BEST);
        stats.best_schedule         = new_solution;
        stats.best_index_           = stats.current_index_;

    } else if (new_solution < solution) {
        nhs.inform(NHS_Outcome::IMPROVED);

    } else {
        nhs.inform(NHS_Outcome::ACCEPTED);
    }


    if (stats.track_) {
        // kept for @ref Problem::inform_rejected, since on rejection the replica stays on `solution`.
        stats.current_registry = TrackRegistry{
            .eval                   = solution.evalSol,
            .objective              = decoder.objective(solution),
            .resource_consumption   = solution.resource_consumption,
            .makespan               = solution.makespan,
            .transited              = 0u,
            .source_replica         = solution.source_replica,
            .temperature            = stats.temperature_,
        };
        stats.track(new_solution, true, false);
    }

    return new_solution;
}

