/**
 *  @file       <MURSER/constructive.cpp>
 *  @brief		Constructive heuristics of the sequence variant, the greedy, random and greedy-random ones.
 *  @date       August 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 40, 150, 100 }
#define HLOG_MODULE_NAME    "Constructive"

#include <math.h>
#include <algorithm> // for `std::shuffle()` and others...

#include "murser-problem.hpp"
using namespace MURSER;


Schedule Constructive_GreedyMakespan::construct(const MURSER_Instance & instance)
{
    constexpr bool log_ = true;
    (void) log_;

    const ScheduleDecoder decoder(instance);

    Schedule solution;
    decoder.init(solution);

    // Tracks if the given job is already scheduled.
    std::vector<bool> is_job_scheduled(instance.job_qtt, false);

    // Tracks how many jobs were scheduled.
    uint32_t scheduled_job_count = 0u;

    while (scheduled_job_count < instance.job_qtt) {

        // Tracking the best scheduling result.
        struct {
            Time makespan          = TIME_MAX; // best.makespan == max(best.completion_time, current_makespan)
            Time completion_time   = TIME_MAX; // double-buffering to avoid recomputations...
            MachineID machine_id   = NULL_MACHINE;
            JobID job_id           = NULL_JOB;
        } best;

        for (JobID job_id = 0u; job_id < instance.job_qtt; ++ job_id) {

            if (is_job_scheduled[job_id])
                // already scheduled: ignore...
                continue;


            // Tracking the best scheduling result for the given job.
            Time best_makespan_machine  = TIME_MAX;
            Time _best_completion_time  = TIME_MAX;
            MachineID _best_machine_id  = NULL_MACHINE;

            for (MachineID machine_id = 0u; machine_id < instance.machine_qtt; ++ machine_id) {

                MURSER_MachineProperties & machine = solution.machines.at(machine_id);

                // @TODO position as well!!

                // The completion time after scheduling the job on the machine.
                const Time new_completion_time =
                    std::max(machine.completion_time, instance.release_times.at(job_id)) + // Job starting time
                    instance.processing_times.at(job_id).at(machine_id) + // P[i][j]
                    instance.setup(machine_id, machine.last(), job_id); // S[i][j][k]

                const Time new_makespan = std::max(new_completion_time, solution.makespan);

                // Updating the best makespan for each machine on the given job
                if (new_makespan < best_makespan_machine) {
                    best_makespan_machine   = new_makespan;
                    _best_completion_time   = new_completion_time;
                    _best_machine_id        = machine_id;
                }
            }


            // Updating the best global makespan.
            if (best_makespan_machine < best.makespan) {
                best.makespan           = best_makespan_machine;
                best.completion_time    = _best_completion_time;
                best.machine_id         = _best_machine_id;
                best.job_id             = job_id;
            }

        }


        if ((best.machine_id == NULL_MACHINE) || (best.job_id == NULL_JOB)) {
            // This isn't supposed to happen. In that case: abort. Don't even need a message.
            return solution;
        }

        hlog_trace("Best insertion: J" HLOG_FMT_UINT " at M" HLOG_FMT_UINT " ",
            best.job_id, best.machine_id);


        // Essentially, integrating the argmin Cmax^{ j, k } into the schedule.
        decoder.insert(solution, best.machine_id, best.job_id);


        // Scheduled... Neeeext
        is_job_scheduled[best.job_id] = true;
        ++ scheduled_job_count;
    }

    return solution;
}


Schedule Constructive_Random::construct(const MURSER_Instance & instance)
{
    const ScheduleDecoder decoder(instance);
    Schedule schedule;

    std::vector<JobID> jobs_permutation(instance.job_qtt, 0u);
    std::iota(jobs_permutation.begin(), jobs_permutation.end(), 0u);

    uint32_t attempt = 0u;
    constexpr uint32_t max_attempts = 1u; // @TODO raise

    do {
        std::shuffle(jobs_permutation.begin(), jobs_permutation.end(), rng.rng_);

        decoder.init(schedule);


        // Decision.
        for (uint32_t job_index = 0u, l = instance.job_qtt; job_index < l; ++ job_index) {
            const JobID job_id = jobs_permutation[job_index];

            const MachineID random_machine_id   = rng.machine();
            const MURSER_MachineProperties & machine = schedule.machines.at(random_machine_id);

            // its end included: [0, allocated].
            const uint32_t random_index         = rng.uint32() % (machine.allocated + 1u);
            decoder.insert(schedule, random_machine_id, job_id, random_index);
        }


        if (schedule.feasible) {
            break;
        }

    } while ((++ attempt) < max_attempts);

    return schedule;
}


Schedule Constructive_GreedyRandom::construct(const MURSER_Instance & instance)
{   /*
     *  As in the constructive part of grasp...
     */

    constexpr bool log_ = false;

    const auto alpha_ = std::clamp(alpha, 0.0, 1.0); (void) alpha_; // @TODO clamp the field!
    murser_log(DEBUG, "Greedy/Random constructive heuristic. Alpha: %6.2lf%%", 100.0 * alpha_);

    const ScheduleDecoder decoder(instance);

    Schedule schedule;
    decoder.init(schedule);

    // Tracks if the given job is already scheduled.
    std::vector<bool> is_job_scheduled(instance.job_qtt, false);

    // Tracks how many jobs were scheduled.
    uint32_t scheduled_job_count = 0u;


#if 0
    std::vector<JobID> jobs_permutation(instance.job_qtt - 1u, 0u);
    std::iota(jobs_permutation.begin() + 1, jobs_permutation.end(), 1u);
    std::shuffle(jobs_permutation.begin() + 1, jobs_permutation.end(), rng->rng_);

    std::queue<JobID> jobs;
    for (JobID job_id : jobs_permutation) { jobs.push(job_id); }
#endif

    // GRASP's cached result...
    std::vector<std::vector<std::vector<Time>>> intermediate(instance.job_qtt,
        std::vector<std::vector<Time>>(instance.machine_qtt,
            std::vector<Time>(instance.job_qtt, TIME_MAX)));

    while (scheduled_job_count < instance.job_qtt) {

        // Determining the extremes for inclusion into the schedule.
        // Temporal complexity: O( N^3 M ) (worst case), spatial complexity: O( 1 ).
        struct { Time min = TIME_MAX; Time max = Time(0); } extremes;

        for (JobID job_id = 0u; job_id < instance.job_qtt; ++ job_id) {

            if (is_job_scheduled[job_id]) {
                // already scheduled...
                continue;
            }


            const auto & processing_times_job = instance.processing_times.at(job_id);

            for (MachineID machine_id = 0u; machine_id < instance.machine_qtt; ++ machine_id) {

                //intermediate[job_id][machine_id].assign(instance.job_qtt, TIME_MAX);

                const MURSER_MachineProperties & machine = schedule.machines.at(machine_id);
                const auto & machine_seq = machine.sequence;
                const Time processing_time = processing_times_job.at(machine_id);

                // Tracks the original completion time.
                // Cached result to be used sequentially...
                Time ct                     = Time(0);

                // none before the first position.
                JobID current_job_id = NULL_JOB;

                for (uint32_t index = 0u; index <= machine.allocated; ++ index) {
                    //  Computing insertion's cost at this position.
                    //  Last index corresponding to scheduling at the end.
                    //  Temporal complexity: O( H_i ).

                    const Time previous_ct      = ct;
                    JobID previous_job_id       = current_job_id;
                    Time current_taken_time     = Time(0);

                    if (index < machine.allocated) {
                        current_job_id = machine_seq.at(index);

                        current_taken_time =
                            instance.setup(machine_id, previous_job_id, current_job_id) + // S[i][j][k] - Setup on that position...
                            instance.processing_times.at(current_job_id).at(machine_id); // P[j][i] - Processing time...

                        ct = std::max(ct, instance.release_times.at(current_job_id)) + current_taken_time;
                    }


                    //  Actually computing the solution's evaluation from the inclusion...
                    Time new_completion_time =
                        std::max(previous_ct, instance.release_times.at(job_id)) + // Base start time...
                        instance.setup(machine_id, previous_job_id, job_id) +
                        processing_time;

                    JobID current_job_id2 = job_id;

                    for (uint32_t index2 = index; index2 < machine.allocated; ++ index2) {
                        previous_job_id = current_job_id2;
                        current_job_id2 = machine_seq.at(index2);

                        new_completion_time =
                            std::max(new_completion_time, instance.release_times.at(current_job_id2)) +
                            instance.setup(machine_id, previous_job_id, current_job_id2) +
                            instance.processing_times.at(current_job_id2).at(machine_id);
                    }


                    // New makespan resulting of the insertion.
                    const Time new_makespan = std::max(new_completion_time, schedule.makespan);
                    intermediate[job_id][machine_id][index] = new_makespan;


                    // Update both independently.
                    extremes.min = std::min(extremes.min, new_makespan);
                    extremes.max = std::max(extremes.max, new_makespan);

                    // New resource consumption.
                    //const Resource resource_consumption = (active + processing_time) * instance.resc_rates.at(machine_id);
                }
            }
        }

        hlog_trace("Extremes: < " HLOG_FMT_UINT ", " HLOG_FMT_UINT " >", extremes.min, extremes.max);


        // Restricted candidate list.
        struct RCL_Index {
            JobID       job_id;
            MachineID   machine_id;
            uint32_t    index;
        };

        const Time rcl_factor = extremes.min + (uint32_t) (alpha * ((double) extremes.max - (double) extremes.min));
        std::vector<RCL_Index> rcl;
        hlog_trace("RCL factor: " HLOG_FMT_UINT, rcl_factor);

        for (JobID job_id = 0u; job_id < instance.job_qtt; ++ job_id) {
            if (is_job_scheduled[job_id]) {
                // Already scheduled: ignore...
                continue;
            }

            for (MachineID machine_id = 0u; machine_id < instance.machine_qtt; ++ machine_id) {
                for (uint32_t index = 0u, l =  schedule.machines.at(machine_id).allocated; index <= l; ++ index) {
                    if (intermediate[job_id][machine_id][index] <= rcl_factor) {
                        rcl.push_back(RCL_Index{
                            .job_id         = job_id,
                            .machine_id     = machine_id,
                            .index          = index,
                        });
                    }
                }
            }
        }

        hlog_trace("RCL size: " HLOG_FMT_UINT, (uint32_t) rcl.size());


        if (rcl.size() == 0u) {
            // wasn't supposed to happen... Ever.
            murser_log(FATAL, "INCONSISTENCY %u", rcl_factor);
            break;
        }


        // Sampling a random insertion from the list...
        const uint32_t random_index = rng.uint32() % (uint32_t) rcl.size();
        const RCL_Index & rcl_index = rcl[random_index];

        hlog_trace("Insertion: J" HLOG_FMT_UINT " at M" HLOG_FMT_UINT " ", rcl_index.job_id, rcl_index.machine_id);

        // Committing the insertion.
        decoder.insert(schedule, rcl_index.machine_id, rcl_index.job_id, rcl_index.index);


        ++ scheduled_job_count;
        is_job_scheduled[rcl_index.job_id] = true;
    }


    return schedule;
}
