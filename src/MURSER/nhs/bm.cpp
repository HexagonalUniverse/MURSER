/**
 *  @file       <MURSER/nhs/bm.cpp>
 *  @brief      Better machines framework, with its control, the @ref BM_Movement pipeline, the repair loop and @ref BM_RandomTransfer.
 *  @date       October 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 40, 150, 100 }
#define HLOG_MODULE_NAME    "NHS-BM"
#include "../murser-problem.hpp"
using namespace MURSER;


#include <PTAPI/ExecTime.hpp>


#if REGISTER_REPAIR
#include <fstream>


struct RepairRegistry {
    struct RepairMove   move;
    uint32_t            elapsed;
    Time                new_makespan;
    Resource            new_resource_consumption;
};


static inline void
write_repair_csv_(const std::vector<RepairRegistry> & registries, const char * filename)
{
    std::ofstream file(filename);

    file << "JobID,MachineID,Position,Elapsed,Makespan,ResourceConsumption\n";

    for (const RepairRegistry & entry : registries) {
        file    << entry.move.job_id << ','
                << entry.move.machine_id << ','
                << entry.move.position << ','
                << entry.elapsed << ','
                << entry.new_makespan << ','
                << entry.new_resource_consumption << '\n';
    }
}
#endif





/*
 *
 *  Control
 *
 */

/**
 *  @brief      Build a map from the job back to its machine on the solution.
 *  @details    T \in O(n), S \in O(m)
 */
static inline void
_build_inverse_sequences(
    std::vector<MachineID> & inverse_sequences,
    std::vector<uint32_t> & inverse_indexes,
    const Schedule & sol, const MURSER_Instance & instance)
{
    inverse_sequences.clear();
    inverse_sequences.resize(instance.job_qtt);

    inverse_indexes.clear();
    inverse_indexes.resize(instance.job_qtt);

    std::vector<uint32_t> indexes(instance.machine_qtt, 0u);

    MachineID machine_id = 0u;

    for (const MURSER_MachineProperties & prop : sol.machines) {

        for (JobID job_id : prop.sequence) {
            inverse_sequences.at(job_id)    = machine_id;
            inverse_indexes.at(job_id)      = indexes[machine_id] ++;
        }

        ++ machine_id;
    }
}


/**
 *  @brief      Re-indexes a single machine's jobs on the inverse maps.
 *  @details    T \in O(|seq|)
 */
static inline void
_reindex_machine(
    std::vector<MachineID> & inverse_sequences,
    std::vector<uint32_t> & inverse_indexes,
    const Schedule & sol, const MachineID machine_id)
{
    const std::vector<JobID> & sequence = sol.machines.at(machine_id).sequence;

    for (uint32_t index = 0u; index < (uint32_t) sequence.size(); ++ index) {
        const JobID job_id = sequence[index];

        inverse_sequences.at(job_id)    = machine_id;
        inverse_indexes.at(job_id)      = index;
    }
}


/**
 *  @brief      Builds the set of machines that consume fewer resources than `this_machine_id` for the given job.
 *  @details    T \in O(m)
 */
static inline void
_build_better_machines_job(
    std::vector<MachineID> & better_machines_job,
    const JobID job_id, const MachineID this_machine_id,
    const MURSER_Instance & instance)
{
    better_machines_job.clear();

    const Resource current_consumption =
        instance.processing_times.at(job_id).at(this_machine_id) *
        instance.resc_rates.at(this_machine_id);

    for (MachineID machine_id = 0u; machine_id < instance.machine_qtt; ++ machine_id) {
        const Resource target_consumption =
            instance.processing_times.at(job_id).at(machine_id) *
            instance.resc_rates.at(machine_id);

        if (target_consumption < current_consumption) {
            //hlog_trace("B[" HLOG_FMT_UINT "] += " HLOG_FMT_UINT ".", job_id, machine_id);
            better_machines_job.push_back(machine_id);
        }
    }
}


/**
 *  @brief      Builds a matrix that tracks which machines are better for the given jobs.
 *  @param inverse_sequences    A map from the job to the machine.
 */
static inline void
_build_better_machines(
    std::vector<std::vector<MachineID>> & better_machines,
    const std::vector<MachineID> & inverse_sequences,
    const MURSER_Instance & instance)
{
    better_machines.clear();
    better_machines.resize(instance.job_qtt);

    for (JobID job_id = 0u; job_id < instance.job_qtt; ++ job_id) {
        _build_better_machines_job(better_machines.at(job_id), job_id, inverse_sequences.at(job_id), instance);
    }
}


void BM_RepairControl::build(const Schedule & solution, const MURSER_Instance & instance)
{
    _build_inverse_sequences(inverse_sequences, inverse_indexes, solution, instance);
    _build_better_machines(better_machines, inverse_sequences, instance);
}


void BM_RepairControl::update(const Schedule & solution, const MURSER_Instance & instance,
                              const JobID job_id, const MachineID from_machine, const MachineID to_machine)
{
    //  Only the two touched sequences had their indexes shifted.
    _reindex_machine(inverse_sequences, inverse_indexes, solution, from_machine);

    if (to_machine != from_machine) {
        _reindex_machine(inverse_sequences, inverse_indexes, solution, to_machine);
    }

    //  The better machines depend only on the job's own machine, so only the moved job changed.
    _build_better_machines_job(better_machines.at(job_id), job_id, inverse_sequences.at(job_id), instance);
}





/*
 *
 *  The repair method
 *
 */

HSCHED_INTERNAL uint32_t
MURSER::repair_with_better_machines(
    const MURSER::Instance & instance,
    const uint32_t repairs_max,
    bool log_,
    struct MURSER::BM_Movement & movement,
    MURSER::Schedule & solution)
{
    if (movement.decoder.decode(solution)) {
        // nothing to be done, already viable.
        return 0u;
    }


#if REGISTER_REPAIR
    std::vector<struct RepairRegistry> registries;
#endif


    // Auxiliar control structure to guide the repairing, owned by the movement.
    // Holds the `better_machines`.
    // Built in full once, then delta-updated after each move.
    movement.control.build(solution, instance);

    /*
     *  The repair loop: performs up to `repairs_max` repairs on the solution as an endeavor to make it feasible.
     */

    uint32_t attempts = 0u;
    while ((attempts < repairs_max) && (! solution.is_valid())) {

        /*
         *  Selecting the repairing move.
         */

        RepairMove move;
        //PTAPI::ExecTime exec_time;

        if (! movement.select(solution, instance, move)) {
            // no job has a better machine, so there's no work to be done.
            murser_log(TRACE, "No update.");
            break;
        }

        //const uint32_t elapsed = (uint32_t) exec_time.getTimeMs(); (void) elapsed;
        //murser_log(DEBUG, "Selection took " HLOG_FMT_UINT " [ms]", elapsed);


        /*
         *  Commiting it.
         */

        const MachineID from_machine = movement.commit(instance, move, solution);
        ++ attempts; // only committed moves count.

        murser_log(TRACE, "Repair: with makespan " HLOG_FMT_UINT " [T], reschedule J" HLOG_FMT_UINT " from M" HLOG_FMT_UINT " into M" HLOG_FMT_UINT " at " HLOG_FMT_UINT ". %f",
            solution.makespan, move.job_id, from_machine, move.machine_id, move.position, solution.resource_ratio);

#if REGISTER_REPAIR
        registries.push_back(RepairRegistry {
            .move                       = move,
            .elapsed                    = elapsed,
            .new_makespan               = solution.makespan,
            .new_resource_consumption   = solution.resource_consumption,
        });
#endif
    }


#if REGISTER_REPAIR
    static uint32_t registry_id = 0u;
    ++ registry_id;

    /*
     *  Saving it to a file.
     */

    char filepath[1024] = { 0 };
    snprintf(filepath, sizeof(filepath), "data/synthetic/repair-registry-%u.csv", registry_id);
    write_repair_csv_(registries, filepath);
#endif

    murser_log(DEBUG, "Repair ended with " HLOG_FMT_UINT " fix operations.", attempts);
    return attempts;

    //return solution.set_instance(instance);
}


/*
 *
 *  Movements
 *
 */

MachineID MURSER::BM_Movement::commit(
    const MURSER::Instance & instance,
    const RepairMove & move,
    MURSER::Schedule & solution)
{
    const MachineID from_machine = control.inverse_sequences[move.job_id];

    decoder.reallocate(
        solution,
        from_machine,
        control.inverse_indexes[move.job_id],
        move.machine_id,
        move.position);

    // delta update, only on what the move touched.
    control.update(solution, instance, move.job_id, from_machine, move.machine_id);

    return from_machine;
}


bool MURSER::BM_Movement::transit(MURSER::Schedule & schedule)
{
    const MURSER::Instance & instance = decoder.get_instance();

    // the schedule is arbitrary, so it's built in full.
    control.build(schedule, instance);

    RepairMove move;
    if (! select(schedule, instance, move)) {
        return false;
    }

    (void) commit(instance, move, schedule);
    return true;
}


bool MURSER::BM_Movement::select(
    const MURSER::Schedule & solution, const MURSER::Instance & instance,
    RepairMove & move)
{
    const bool log_ = false;

    //  1st step: Sampling the job.
    const JobID selected_job = sample_job(solution, instance);
    murser_log(TRACE, "Selected: J" HLOG_FMT_UINT ". |BM| = " HLOG_FMT_UINT, selected_job, (uint32_t) control.better_machines.at(selected_job).size());
    if (selected_job == NULL_JOB)
        return false;

    else if (control.better_machines.at(selected_job).size() == 0u) {
        for (JobID job_id = 0u; job_id < instance.job_qtt; ++ job_id) {
            if (control.better_machines.at(job_id).size() > 0) {
                hlog_info("BUT J" HLOG_FMT_UINT " has |BM| = " HLOG_FMT_UINT ".", job_id, (uint32_t) control.better_machines.at(job_id).size());
                break;
            }
        }
    }

    hlog_assert(control.better_machines.at(selected_job).size() > 0u);

    //  2nd step: Sampling the machine.
    const MachineID selected_machine_id = sample_machine(solution, instance, selected_job);
    hlog_trace("Selected: M" HLOG_FMT_UINT ".", selected_machine_id);

    if (selected_machine_id == NULL_MACHINE) {
        throw hlog::exception("Inconsistency");
    }


    //  3rd step: Sampling the position.
    const uint32_t selected_index = sample_index(solution, instance, selected_job, selected_machine_id);
    hlog_trace("Selected: I" HLOG_FMT_UINT ".", selected_index);

    hlog_assert(selected_index <= solution.machines.at(selected_machine_id).allocated);


    // The move.
    move = RepairMove {
        .job_id         = selected_job,
        .machine_id     = selected_machine_id,
        .position       = selected_index,
    };

    return true;
}


/**
 *  @brief      Random repair strategy.
 *  @details    Strategy: selects a random job, with non-null `better_machines`, and schedule it on a random position
 *              in one of the better machines. In that way, there's three degrees of randomness...
 */
JobID MURSER::BM_RandomTransfer::sample_job(const Schedule & solution, const MURSER_Instance & instance)
{   (void) solution;

    if (jobs.empty()) {
        // Inserting all jobs...
        jobs.resize(instance.job_qtt, JobID(0));
        std::iota(jobs.begin(), jobs.end(), 0);
    }

    //  Determining a random job permutation.
    //  They will be sequentially check if have a 'better machine'.
    std::shuffle(jobs.begin(), jobs.end(), rng.rng_);

    JobID selected_job_id = NULL_JOB;
    for (JobID job_id_ : jobs) {
        if (control.better_machines.at(job_id_).empty()) {
            // doesn't have at least one better machine...
            continue;
        }

        selected_job_id = job_id_;
        break;
    }

    // If reached this point without updating the move, then there's something wrong.
    // Letting the caller to determine whether that this is an invalid instance.
    return selected_job_id;
}


MachineID MURSER::BM_RandomTransfer::sample_machine(const Schedule & solution, const MURSER_Instance & instance, const JobID selected_job_id)
{   (void) solution; (void) instance;

    // The machine, among the job's better ones.
    const std::vector<MachineID> & better_machines = control.better_machines.at(selected_job_id);

    return better_machines.at(rng.uint32() % (uint32_t) better_machines.size());
}


uint32_t MURSER::BM_RandomTransfer::sample_index(const Schedule & solution, const MURSER_Instance & instance, const JobID selected_job_id, const MachineID selected_machine_id)
{   (void) instance; (void) selected_job_id;

    return rng.uint32() % (solution.machines.at(selected_machine_id).allocated + 1u); // random position, its end included
}
