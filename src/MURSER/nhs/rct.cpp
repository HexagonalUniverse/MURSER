/**
 *  @file       <MURSER/nhs/rct.cpp>
 *  @brief      @ref RCT, the Ranked Completion Time machine selection, with @ref RCT_Swap and @ref RCT_Transfer.
 *  @date       October 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 40, 150, 100 }
#define HLOG_MODULE_NAME    "NHS-RCT"
#include "../murser-problem.hpp"
using namespace MURSER;


#include <algorithm>
#include <PTAPI/ExecTime.hpp>


#define DEBUG_TRANSIT   0


/*
 *
 *  Ranked Completion Time Random Swap
 *
 */

const MURSER::MachineProperties & RCT::sample_machine(const MURSER::Schedule & schedule, bool first)
{
    // Random experiments.
    // Theta( 1 ) spatial and temporal complexities.

    if (first) {
        // First machine is one the worse among them.
        const uint32_t index_1 = machine1_decision(rng);
        return schedule.machines.at(machine_ids[index_1]);
    }

    // The second one is freely any another.
    return schedule.machines.at(rng.machine());
}


bool RCT::preprocess(const Schedule & schedule)
{
    const MURSER::Instance & instance = decoder.get_instance();

    if (! loaded_instance) {
        // lazy evaluation on the instance...
        load(instance);
    }


#if DEBUG_TRANSIT
    PTAPI::ExecTime exec_time;
#endif

    //  Assembling the candidate list.
    //  A partial sort is more than enough...
    //  O( M log { M c } ) temporal complexity, M = instance.machine_qtt, c = candidate_ratio.
    //  PROFILING: 7 [us] for 20 machines with @ref std::sort. OK
    //  Less still with @ref std::partial_sort: 4 [u]. Good enough.
    std::partial_sort(machine_ids.begin(), machine_ids.begin() + machine_qtt, machine_ids.end(), [&schedule](MachineID mid1, MachineID mid2) {
        const MURSER::MachineProperties & m1 = schedule.machines[mid1];
        const MURSER::MachineProperties & m2 = schedule.machines[mid2];

        // in decreasing order...
        return m1.completion_time > m2.completion_time;
    });

#if DEBUG_TRANSIT
    const uint64_t elapsed_us = exec_time.getTimeUs();
    hlog_debug("Elapsed: " HLOG_FMT_UINT64 " [us]", elapsed_us);

    {
        char sbuffer[4096];
        hlog_sprint_vec_uint((uint32_t) machine_ids.size(), (uint32_t *) machine_ids.data(), sbuffer, sizeof(sbuffer));
        hlog_debug("Machine IDs: %s", sbuffer);

        for (uint32_t index = 0u; index < instance.machine_qtt; ++ index) {
            cts[index] = schedule.machines[machine_ids[index]].completion_time;
        }

        hlog_sprint_vec_uint(instance.machine_qtt, cts.data(), sbuffer, sizeof(sbuffer));
        hlog_debug("Machine CTs: %s", sbuffer);
    }
#endif


    // Scoring the candidate list.
    // Geometric distribution...
    double w        = 1.0; // accumulated weight.
    const double r  = 1.0 - gd_p; // decay ratio.

    for (uint32_t index = 0u; index < machine_qtt; ++ index) {
        machines1_rank[index] = w;
        w *= r;
    }

    // setting the candidate weights.
    machine1_decision.set(machines1_rank.begin(), machines1_rank.begin() + machine_qtt);

    std::vector<double> probs = machine1_decision.probabilities();
    (void) probs;

    // Followingly, the random experiments have:
    // Theta( 1 ) spatial and temporal complexities.
    return true;
}
