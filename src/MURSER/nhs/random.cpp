/**
 *  @file       <MURSER/nhs/random.cpp>
 *  @brief      Random framework #1, with @ref RandomMovement1's decision pipeline, @ref RandomSwap and @ref RandomTransfer.
 *  @date       October 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 40, 150, 100 }
#define HLOG_MODULE_NAME    "NHS-Random"
#include "../murser-problem.hpp"
using namespace MURSER;


#define TRACE_TRANSIT   0


/*
 *
 *  Random framework #1
 *
 */

const MURSER::MachineProperties & RandomMovement1::sample_machine(const MURSER::Schedule & schedule, bool first)
{
    (void) first;
    return schedule.machines.at(rng.machine());
}


uint32_t RandomMovement1::sample_job_index(const MURSER::Schedule & schedule, const MURSER::MachineProperties & machine, bool first)
{
    // totally independent of the parameters...
    (void) schedule;
    (void) first;

    if (machine.allocated == 0u) {
        return 0u;
    }

    return rng.uint32() % machine.allocated;
}


bool RandomMovement1::transit(MURSER::Schedule & schedule)
{
    if (! preprocess(schedule)) {
        // canceled early.
        return false;
    }

    const MURSER_MachineProperties & machine_1 = sample_machine(schedule, true);
    const MURSER_MachineProperties & machine_2 = sample_machine(schedule, false);

    const uint32_t job_index_1 = sample_job_index(schedule, machine_1, true);
    const uint32_t job_index_2 = sample_job_index(schedule, machine_2, false);

    // Actually moving.
    return move(schedule, machine_1, machine_2, job_index_1, job_index_2);
}


bool RandomSwap::move(MURSER::Schedule & schedule, const MURSER::MachineProperties & machine_1, const MURSER::MachineProperties & machine_2, uint32_t job_index_1, uint32_t job_index_2)
{
#if TRACE_TRANSIT
    {
        hlog_trace("#" HLOG_FMT_UID ": M" HLOG_FMT_UINT " J" HLOG_FMT_UINT " <-> M" HLOG_FMT_UINT " J" HLOG_FMT_UINT "." ,
            (size_t) schedule.solution_id,
            machine_1.machine_id,
            machine_1.sequence.at(job_index_1),
            machine_2.machine_id,
            machine_2.sequence.at(job_index_2)
            );
    }
#endif

    if ((machine_1.allocated == 0u) || (machine_2.allocated == 0u)) {
        // one of them has no job to be rescheduled.
        return false;
    }

    if ((machine_1.machine_id == machine_2.machine_id) && (job_index_1 == job_index_2)) {
        // the job with itself, no move.
        return false;
    }


    decoder.swap(schedule, machine_1.machine_id, machine_2.machine_id, job_index_1, job_index_2);
    return true;
}


bool RandomTransfer::move(MURSER::Schedule & schedule, const MURSER::MachineProperties & machine_1, const MURSER::MachineProperties & machine_2, uint32_t job_index_1, uint32_t job_index_2)
{
#if TRACE_TRANSIT
    {
        hlog_trace("#" HLOG_FMT_UID ": M" HLOG_FMT_UINT " J" HLOG_FMT_UINT " -> M" HLOG_FMT_UINT " at #" HLOG_FMT_UINT "." ,
            (size_t) schedule.solution_id,
            machine_1.machine_id,
            machine_1.sequence.at(job_index_1),
            machine_2.machine_id,
            job_index_2
            );
    }
#endif

    if (machine_1.allocated == 0u) {
        // transferring from a machine with no jobs.
        return false;
    }

    if (machine_1.machine_id == machine_2.machine_id) {
        if (job_index_1 == job_index_2) {
            // same position, no move.
            return false;
        }

        if (job_index_2 > job_index_1) {
            -- job_index_2;
        }

    } else {
        // onto another machine, its end included: [0, allocated].
        job_index_2 = rng.uint32() % (machine_2.allocated + 1u);
    }


    decoder.reallocate(schedule, machine_1.machine_id, job_index_1, machine_2.machine_id, job_index_2);
    return true;
}
