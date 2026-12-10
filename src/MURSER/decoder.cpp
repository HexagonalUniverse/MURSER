/**
 *  @file       <MURSER/decoder.cpp>
 *  @brief		Solution decoder, with the full decoding, the moves and their delta evaluation.
 *  @date       November 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 40, 150, 100 }
#define HLOG_MODULE_NAME    "Decoder"

#include "decoder.hpp"
using namespace MURSER;


MURSER_ScheduleDecoder::
MURSER_ScheduleDecoder(const MURSER_Instance & instance_) : instance(&instance_)
{

}


void MURSER::ScheduleDecoder::
init(Schedule & schedule) const
{
    schedule.machines.assign(instance->machine_qtt, MURSER_MachineProperties{});

    MachineID machine_id = 0u;
    for (MURSER_MachineProperties & machine : schedule.machines) {
        machine.machine_id = machine_id ++;
    }

    decode(schedule);
}



/*
 *
 *  Machine
 *
 */

/**
 *  Decodes the machine from its sequence, giving its completion and idle times.
 *  T \\in \\Theta( |seq| ).
 */
static inline void
decode_machine_(const MURSER_Instance & instance, MURSER_MachineProperties & machine)
{
    const MachineID machine_id  = machine.machine_id;

    // the last job's finish time, gradually increased.
    Time completion_time    = Time(0u);
    Time idle_time          = Time(0u);
    JobID last_job_id       = NULL_JOB;

    for (const JobID job_id : machine.sequence) {
        const Time start_time = std::max(completion_time, instance.release_times.at(job_id));

        // waiting on the release.
        idle_time += start_time - completion_time;

        completion_time =
            start_time +
            instance.processing_times.at(job_id).at(machine_id) +
            instance.setup(machine_id, last_job_id, job_id);

        last_job_id = job_id;
    }


    machine.completion_time = completion_time;
    machine.idle_time = idle_time;
}


/** LSE's term of a machine: \\exp{ \\beta * ( completion_time - makespan ) / scale }. */
static inline double lse_term_(const MURSER_Instance & instance, const Time completion_time, const Time makespan)
{
    return std::exp(
        instance.eval_beta * ((double) completion_time -
            (double) makespan) / instance.eval_scale
        );
}



/*
 *
 *  Evaluation
 *
 */

double MURSER::ScheduleDecoder::
objective(const Schedule & schedule) const noexcept
{
    return
        // Integral part: makespan.
        ((double) schedule.makespan) +

        // Fractional part: consumption ratio.
        schedule.resource_ratio +

        // Penalty on resc. consumption.
        instance->resc_penalty * std::max( 0.0 , schedule.resource_ratio - 1.0 );
}


void MURSER::ScheduleDecoder::
evaluate_(Schedule & schedule) const
{
    schedule.resource_ratio = (double) schedule.resource_consumption / (double) instance->resc_budget;

    // auxiliary term from the aggregates, in O(1).
    const double machine_qtt    = (double) schedule.machines.size();
    const double makespan       = (double) schedule.makespan;
    double aux                  = 0.0;

    switch (instance->eval_aux) {
    case EVAL_AUX_NONE:     break;
    case EVAL_AUX_LOAD:     aux = (double) schedule.completion_sum / machine_qtt; break;
    case EVAL_AUX_QUAD:     aux = (makespan > 0.0) ? ((double) schedule.completion_sq_sum / (machine_qtt * makespan)) : 0.0; break;
    case EVAL_AUX_COUNT:    aux = makespan * (double) (schedule.bottleneck_count - 1u) / machine_qtt; break;
    case EVAL_AUX_IDLE:     aux = (double) schedule.idle_sum / machine_qtt; break;
    case EVAL_AUX_LSE:      aux = (instance->eval_scale / instance->eval_beta) * std::log(schedule.lse_sum); break;
    }


    // if no auxiliar eval. method, the objective remains untouched...
    schedule.evalSol = (instance->eval_weight * aux) + objective(schedule);


    // feasibility bases only on the resc. consumption.
    schedule.feasible = schedule.resource_consumption <= instance->resc_budget;
}


void MURSER::ScheduleDecoder::
update_makespan_(Schedule & schedule, MachineID machine_id_1, Time completion_time_1, MachineID machine_id_2, Time completion_time_2) const
{
    const MURSER_MachineProperties & machine_1 = schedule.machines.at(machine_id_1);
    const MURSER_MachineProperties & machine_2 = schedule.machines.at(machine_id_2);

    const MURSER_MachineProperties & top = (machine_1.completion_time >= machine_2.completion_time) ? machine_1 : machine_2;

    // machines at the makespan, kept only on count. the same machine twice counts once.
    const bool count = (instance->eval_aux == EVAL_AUX_COUNT);
    const bool same  = (machine_id_1 == machine_id_2);

    if (top.completion_time >= schedule.makespan) {
        // the bottleneck is now one of them.
        if (count) {
            if (top.completion_time > schedule.makespan) {
                schedule.bottleneck_count = 0u;

            } else {
                // same makespan, so take theirs out and add them back below.
                schedule.bottleneck_count -= ((completion_time_1 == schedule.makespan) ? 1u : 0u) +
                                             (((! same) && (completion_time_2 == schedule.makespan)) ? 1u : 0u);
            }

            schedule.bottleneck_count += ((machine_1.completion_time == top.completion_time) ? 1u : 0u) +
                                         (((! same) && (machine_2.completion_time == top.completion_time)) ? 1u : 0u);
        }

        schedule.makespan           = top.completion_time;
        schedule.bottleneck_machine = top.machine_id;

    } else if ((completion_time_1 == schedule.makespan) || (completion_time_2 == schedule.makespan)) {
        // the bottleneck was one of them and dropped, so sweep for the new max.
        schedule.makespan           = Time(0u);
        schedule.bottleneck_machine = 0u;
        schedule.bottleneck_count   = 0u;

        // \Theta( m ) sweep.
        for (const MURSER_MachineProperties & machine : schedule.machines) {

            if (machine.completion_time > schedule.makespan) {

                schedule.makespan           = machine.completion_time;
                schedule.bottleneck_machine = machine.machine_id;
                schedule.bottleneck_count   = 1u;

            } else if (count && (machine.completion_time == schedule.makespan)) {

                ++ schedule.bottleneck_count;
            }

        }

    }

    // otherwise, the bottleneck is elsewhere:
    // same makespan, same machines at it.
}


void MURSER::ScheduleDecoder::
update_aggregates_(Schedule & schedule, MachineID machine_id_1, Time completion_time_1, Time idle_time_1,
                   MachineID machine_id_2, Time completion_time_2, Time idle_time_2, Time makespan) const
{
    const MURSER_MachineProperties & machine_1 = schedule.machines.at(machine_id_1);
    const MURSER_MachineProperties & machine_2 = schedule.machines.at(machine_id_2);

    // the same machine twice counts once.
    const bool same = (machine_id_1 == machine_id_2);

    const uint64_t old_c1 = completion_time_1, new_c1 = machine_1.completion_time;
    const uint64_t old_c2 = completion_time_2, new_c2 = machine_2.completion_time;

    // subtract before adding, since the sums are unsigned. count is kept by update_makespan_.
    switch (instance->eval_aux) {
    case EVAL_AUX_NONE:
    case EVAL_AUX_COUNT:
        break;

    case EVAL_AUX_LOAD:
        schedule.completion_sum = (schedule.completion_sum - old_c1) + new_c1;

        if (! same) {
            schedule.completion_sum = (schedule.completion_sum - old_c2) + new_c2;
        }

        break;

    case EVAL_AUX_QUAD:
        schedule.completion_sq_sum = (schedule.completion_sq_sum - (old_c1 * old_c1)) + (new_c1 * new_c1);

        if (! same) {
            schedule.completion_sq_sum = (schedule.completion_sq_sum - (old_c2 * old_c2)) + (new_c2 * new_c2);
        }
        break;

    case EVAL_AUX_IDLE:
        schedule.idle_sum = (schedule.idle_sum - idle_time_1) + machine_1.idle_time;

        if (! same) {
            schedule.idle_sum = (schedule.idle_sum - idle_time_2) + machine_2.idle_time;
        }
        break;

    case EVAL_AUX_LSE: {
        // take theirs out on the old makespan, rescale the rest to the new one, then add theirs back.
        double sum = schedule.lse_sum - lse_term_(* instance, completion_time_1, makespan);

        if (! same) {
            sum -= lse_term_(* instance, completion_time_2, makespan);
        }

        sum *= lse_term_(* instance, makespan, schedule.makespan);

        sum += lse_term_(* instance, machine_1.completion_time, schedule.makespan);

        if (! same) {
            sum += lse_term_(* instance, machine_2.completion_time, schedule.makespan);
        }

        // the bottleneck's term is 1, so anything below that is rounding.
        schedule.lse_sum = std::max(1.0, sum);
        break;
    }
    }
}



/*
 *
 *  Decoding
 *
 */

bool MURSER::ScheduleDecoder::
decode(Schedule & schedule) const
{
    if (schedule.machines.size() != instance->machine_qtt) {
        throw hlog::exception("The schedule doesn't match the decoder's instance.");
    }


    schedule.resource_consumption   = Resource(0u);
    schedule.makespan               = Time(0u);
    schedule.bottleneck_machine     = 0u;
    schedule.bottleneck_count       = 0u;
    schedule.completion_sum         = 0u;
    schedule.completion_sq_sum      = 0u;
    schedule.idle_sum               = 0u;

    // only the active auxiliary term's aggregate.
    const EvalAux aux = instance->eval_aux;

    for (MURSER_MachineProperties & machine : schedule.machines) {
        const MachineID machine_id = machine.machine_id;

        // only the processing consumes resource.
        Time active_time = Time(0u);
        for (const JobID job_id : machine.sequence) {
            active_time += instance->processing_times.at(job_id).at(machine_id);
        }

        machine.resource_consumption    = active_time * instance->resc_rates.at(machine_id);
        machine.allocated               = (uint32_t) machine.sequence.size();
        decode_machine_(* instance, machine);

        // Updating the makespan.
        if (machine.completion_time > schedule.makespan) {
            schedule.makespan           = machine.completion_time;
            schedule.bottleneck_machine = machine_id;
            schedule.bottleneck_count   = 1u;

        } else if ((aux == EVAL_AUX_COUNT) && (machine.completion_time == schedule.makespan)) {
            ++ schedule.bottleneck_count;
        }

        // Updating the aggregates.
        const uint64_t completion_time = machine.completion_time;

        switch (aux) {
        case EVAL_AUX_LOAD:     schedule.completion_sum     += completion_time; break;
        case EVAL_AUX_QUAD:     schedule.completion_sq_sum  += completion_time * completion_time; break;
        case EVAL_AUX_IDLE:     schedule.idle_sum           += machine.idle_time; break;
        case EVAL_AUX_LSE:
        case EVAL_AUX_NONE:
        case EVAL_AUX_COUNT:
        default:                break;
        }

        // Updating the resource consumption.
        schedule.resource_consumption += machine.resource_consumption;
    }

    // on the final makespan.
    if (aux == EVAL_AUX_LSE) {

        schedule.lse_sum = 0.0;
        for (const MURSER_MachineProperties & machine : schedule.machines) {
            schedule.lse_sum += lse_term_(* instance, machine.completion_time, schedule.makespan);
        }

    }

    evaluate_(schedule);
    return schedule.feasible;
}


void MURSER::ScheduleDecoder::
insert(Schedule & schedule, MachineID machine_id, JobID job_id, uint32_t at) const
{
    MURSER_MachineProperties & machine = schedule.machines.at(machine_id);

    if (at == UINT32_MAX) {
        // tail.
        at = machine.allocated;
    }

    if (at > machine.allocated) {
        throw hlog::exception("Invalid insertion index.");
    }


    const Time completion_time  = machine.completion_time;
    const Time idle_time        = machine.idle_time;
    const Time makespan         = schedule.makespan;

    machine.sequence.insert(machine.sequence.begin() + at, job_id);
    machine.allocated = (uint32_t) machine.sequence.size();


    {   // Delta-eval: resource.
        const Resource consumption = instance->resc_rates.at(machine_id) * instance->processing_times.at(job_id).at(machine_id);

        machine.resource_consumption    += consumption;
        schedule.resource_consumption   += consumption;
    }


    // Delta-eval: makespan and aggregates.
    decode_machine_(* instance, machine);
    update_makespan_(schedule, machine_id, completion_time, machine_id, completion_time);
    update_aggregates_(schedule, machine_id, completion_time, idle_time, machine_id, completion_time, idle_time, makespan);

    evaluate_(schedule);
}



/*
 *
 *  Neighborhood structures
 *
 */

void MURSER::ScheduleDecoder::
reallocate(Schedule & schedule, MachineID from, uint32_t from_index, MachineID to, uint32_t to_index) const
{
    if ((from == to) && (from_index == to_index)) {
        // No work is necessary:
        // transferring to the same position on the same machine.
        return;
    }


    MURSER_MachineProperties & machine_from = schedule.machines.at(from);
    MURSER_MachineProperties & machine_to   = schedule.machines.at(to);

    std::vector<JobID> & sequence_from  = machine_from.sequence;
    std::vector<JobID> & sequence_to    = machine_to.sequence;

    {   // Boundary checks...

        // the final index is within the resulting sequence.
        const uint32_t to_index_max = (uint32_t) sequence_to.size() - ((from == to) ? 1u : 0u);

        if ((from_index >= (uint32_t) sequence_from.size()) || (to_index > to_index_max)) {
            throw hlog::exception("Invalid reallocation index.");
        }
    }


    // before the move.
    const Time completion_time_from = machine_from.completion_time;
    const Time completion_time_to   = machine_to.completion_time;
    const Time idle_time_from       = machine_from.idle_time;
    const Time idle_time_to         = machine_to.idle_time;
    const Time makespan             = schedule.makespan;
    const JobID job_id              = sequence_from[from_index];


    // The move.
    // on the same machine, the final index is the insertion index itself.
    sequence_from.erase(sequence_from.begin() + from_index);
    sequence_to.insert(sequence_to.begin() + to_index, job_id);

    machine_from.allocated  = (uint32_t) sequence_from.size();
    machine_to.allocated    = (uint32_t) sequence_to.size();


    if (from != to) {   // Delta-eval: resource.

        const Resource consumption_from = instance->resc_rates.at(from) * instance->processing_times.at(job_id).at(from);
        const Resource consumption_to   = instance->resc_rates.at(to)   * instance->processing_times.at(job_id).at(to);

        machine_from.resource_consumption   -= consumption_from;
        machine_to.resource_consumption     += consumption_to;

        schedule.resource_consumption       = (schedule.resource_consumption + consumption_to) - consumption_from;
    }


    {   // Delta-eval: makespan & aggregates...
        decode_machine_(* instance, machine_from);

        if (from != to) {
            decode_machine_(* instance, machine_to);
        }

        update_makespan_(schedule, from, completion_time_from, to, completion_time_to);
        update_aggregates_(schedule, from, completion_time_from, idle_time_from, to, completion_time_to, idle_time_to, makespan);
    }


    evaluate_(schedule);
}


void MURSER::ScheduleDecoder::
swap(Schedule & schedule, MachineID machine_id_1, MachineID machine_id_2, uint32_t job_index_1, uint32_t job_index_2) const
{
    if ((machine_id_1 == machine_id_2) && (job_index_1 == job_index_2)) {
        // the job with itself:
        // no move.
        return;
    }

    // job #1 ends where job #2 was.
    reallocate(schedule, machine_id_1, job_index_1, machine_id_2, job_index_2);

    // which pushed job #2 a position:
    // back if job #1 came from before it on the same machine, forward otherwise.
    const uint32_t job_index_2_now = ((machine_id_1 == machine_id_2) && (job_index_1 < job_index_2)) ?
        (job_index_2 - 1u) :
        (job_index_2 + 1u);

    // then job #2 ends where job #1 was.
    reallocate(schedule, machine_id_2, job_index_2_now, machine_id_1, job_index_1);
}



/*
 *
 *  Reading
 *
 */

MachineStatistics MURSER::ScheduleDecoder::
stats(const Schedule & schedule, MachineID machine_id) const
{
    const MURSER_MachineProperties & machine = schedule.machines.at(machine_id);

    // Counting active/idle times...
    Time active_time    = Time(0u);
    Time idle_time      = Time(0u);
    Time total_setup    = Time(0u);

    Time ct             = Time(0);
    JobID last_job_id   = NULL_JOB;

    for (JobID job_id : machine.sequence) {
        const Time setup        = instance->setup(machine_id, last_job_id, job_id);
        const Time & ptime      = instance->processing_times.at(job_id).at(machine_id);
        const Time & release    = instance->release_times.at(job_id);

        const Time start_time = std::max(ct, release);

        active_time += ptime;
        idle_time   += start_time - ct;
        total_setup += setup;

        ct          = start_time + ptime + setup;
        last_job_id = job_id;
    }

    return MachineStatistics {
        .machine_id             = machine_id,
        .scheduled_jobs         = machine.allocated,
        .completion_time        = machine.completion_time,
        .idle_time              = idle_time,
        .active_time            = active_time,
        .total_setup_time       = total_setup,
        .resource_consumption   = machine.resource_consumption,
    };
}
