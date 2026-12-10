/**
 *  @file       <MURSER/solve/local-search.cpp>
 *  @brief		Local search solver, a first-improvement descent over reallocation and swap.
 *  @date       December 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 40, 70, 150 }
#define HLOG_MODULE_NAME    "Solver-LS"
#include "solver.hpp"
using namespace MURSER;

static constexpr bool log_ = true;

#include <algorithm>
#include <cmath>
#include <numeric>
#include <PTAPI/ExecTime.hpp>


/**
 *  The schedule's scalars a move changes, apart from the machines.
 *  Reverting a move restores the machines exactly, and these are restored from here,
 *  so the floating aggregates (lse) don't drift over the rejected moves.
 */
struct schedule_scalars {
    Time        makespan;
    MachineID   bottleneck_machine;
    Resource    resource_consumption;
    double      resource_ratio;
    bool        feasible;
    uint32_t    bottleneck_count;
    uint64_t    completion_sum;
    uint64_t    completion_sq_sum;
    uint64_t    idle_sum;
    double      lse_sum;
    double      eval;
};


static inline schedule_scalars
save_scalars_(const Schedule & schedule) noexcept
{
    return schedule_scalars {
        .makespan               = schedule.makespan,
        .bottleneck_machine     = schedule.bottleneck_machine,
        .resource_consumption   = schedule.resource_consumption,
        .resource_ratio         = schedule.resource_ratio,
        .feasible               = schedule.feasible,
        .bottleneck_count       = schedule.bottleneck_count,
        .completion_sum         = schedule.completion_sum,
        .completion_sq_sum      = schedule.completion_sq_sum,
        .idle_sum               = schedule.idle_sum,
        .lse_sum                = schedule.lse_sum,
        .eval                   = schedule.evalSol,
    };
}


static inline void
restore_scalars_(Schedule & schedule, const schedule_scalars & scalars) noexcept
{
    schedule.makespan               = scalars.makespan;
    schedule.bottleneck_machine     = scalars.bottleneck_machine;
    schedule.resource_consumption   = scalars.resource_consumption;
    schedule.resource_ratio         = scalars.resource_ratio;
    schedule.feasible               = scalars.feasible;
    schedule.bottleneck_count       = scalars.bottleneck_count;
    schedule.completion_sum         = scalars.completion_sum;
    schedule.completion_sq_sum      = scalars.completion_sq_sum;
    schedule.idle_sum               = scalars.idle_sum;
    schedule.lse_sum                = scalars.lse_sum;
    schedule.evalSol                = scalars.eval;
}


/**
 *  If the neighbor is taken, being feasible (unless the current isn't) and strictly better.
 *  Strict, so the descent always ends.
 */
static inline bool
improves_(const Schedule & neighbor, const schedule_scalars & current) noexcept
{
    const double tolerance = 1.0e-9 * std::max(1.0, std::fabs(current.eval));

    return (neighbor.feasible || (! current.feasible)) && (neighbor.evalSol < (current.eval - tolerance));
}


/** Where the job is, its machine and index. */
static void
locate_(const Schedule & schedule, const JobID job_id, MachineID & machine_id, uint32_t & index)
{
    for (const MURSER_MachineProperties & machine : schedule.machines) {
        const auto it = std::find(machine.sequence.begin(), machine.sequence.end(), job_id);

        if (it != machine.sequence.end()) {
            machine_id  = machine.machine_id;
            index       = (uint32_t) (it - machine.sequence.begin());
            return;
        }
    }

    throw hlog::exception("Job not scheduled.");
}


/**
 *  Takes the job's first improving reallocation, with the machines in the given order and the indices in order.
 *  @returns    If it moved.
 */
static bool
reallocate_first_(const ScheduleDecoder & decoder, Schedule & schedule, const JobID job_id,
                  const std::vector<MachineID> & machine_order)
{
    MachineID from      = NULL_MACHINE;
    uint32_t from_index = 0u;
    locate_(schedule, job_id, from, from_index);

    for (const MachineID to : machine_order) {
        // the final index is within the resulting sequence.
        const uint32_t to_index_max = (uint32_t) schedule.machines[to].sequence.size() - ((from == to) ? 1u : 0u);

        for (uint32_t to_index = 0u; to_index <= to_index_max; ++ to_index) {
            if ((from == to) && (from_index == to_index)) {
                continue;
            }

            const schedule_scalars current = save_scalars_(schedule);
            decoder.reallocate(schedule, from, from_index, to, to_index);

            if (improves_(schedule, current)) {
                return true;
            }

            // back where it was.
            decoder.reallocate(schedule, to, to_index, from, from_index);
            restore_scalars_(schedule, current);
        }
    }

    return false;
}


/**
 *  Takes the job's first improving swap. Each pair is tried once a pass, only with jobs ranked after it.
 *  @returns    If it moved.
 */
static bool
swap_first_(const ScheduleDecoder & decoder, Schedule & schedule, const JobID job_id,
            const std::vector<MachineID> & machine_order, const std::vector<uint32_t> & rank)
{
    MachineID machine_1 = NULL_MACHINE;
    uint32_t index_1    = 0u;
    locate_(schedule, job_id, machine_1, index_1);

    for (const MachineID machine_2 : machine_order) {
        const uint32_t size_2 = (uint32_t) schedule.machines[machine_2].sequence.size();

        for (uint32_t index_2 = 0u; index_2 < size_2; ++ index_2) {
            // itself included.
            if (rank[schedule.machines[machine_2].sequence[index_2]] <= rank[job_id]) {
                continue;
            }

            const schedule_scalars current = save_scalars_(schedule);
            decoder.swap(schedule, machine_1, machine_2, index_1, index_2);

            if (improves_(schedule, current)) {
                return true;
            }

            // the swap undoes itself.
            decoder.swap(schedule, machine_1, machine_2, index_1, index_2);
            restore_scalars_(schedule, current);
        }
    }

    return false;
}


/** A construction plus a pass or so, since the descent's length isn't known beforehand. */
uint64_t MURSER::LS_Solver::estimate_execution_time(void) const noexcept
{
    const MURSER_Instance & instance = problem.get_instance();
    const uint64_t n = instance.job_qtt;
    const uint64_t m = instance.machine_qtt;

    // ~ 0.1 [us] per move evaluated, and a pass evaluates ~ n (n + m) + n^2 / 2 moves.
    return 114000llu + (n * (n + m) + (n * n) / 2u) / 10u;
}


MURSER::ExecutionStats MURSER::LS_Solver::solve(MURSER::Schedule & best_schedule)
{
    PTAPI::ExecTime exec_time;

    const MURSER_Instance & instance = problem.get_instance();

    // only a safety cap, since the descent stops on its local optimum. same as the PT's, given or li2025's 10 m n / 1000 [s].
    const double time_cap_sec = (parameters.pt.time_end_value > 0.0) ? parameters.pt.time_end_value
        : (10.0 * (double) instance.machine_qtt * (double) instance.job_qtt) / 1000.0;
    const uint64_t time_cap_us = (uint64_t) std::llround(time_cap_sec * 1.0e6);


    // starting solution from the constructive (and repair) the flags choose, on replica 0.
    Schedule schedule = problem.construction(0u);

    ReplicaState & replica          = problem.get_replica_state(0u);
    const ScheduleDecoder & decoder = replica.decoder;
    MURSER::RNG & rng               = replica.rng;


    // scan order, shuffled each pass.
    std::vector<JobID> jobs(instance.job_qtt);
    std::iota(jobs.begin(), jobs.end(), JobID(0u));

    std::vector<MachineID> machine_order(instance.machine_qtt);
    std::iota(machine_order.begin(), machine_order.end(), MachineID(0u));

    std::vector<uint32_t> rank(instance.job_qtt, 0u);


    uint64_t passes         = 0u;
    uint64_t reallocations  = 0u;
    uint64_t swaps          = 0u;
    bool local_optimum      = false;
    bool capped             = false;

    while ((! local_optimum) && (! capped)) {
        ++ passes;
        bool improved = false;

        std::shuffle(jobs.begin(), jobs.end(), rng.rng_);
        for (uint32_t r = 0u; r < (uint32_t) jobs.size(); ++ r) {
            rank[jobs[r]] = r;
        }


        // reallocation.
        for (const JobID job_id : jobs) {
            if (exec_time.get_time_us() >= time_cap_us) {
                capped = true;
                break;
            }

            std::shuffle(machine_order.begin(), machine_order.end(), rng.rng_);

            if (reallocate_first_(decoder, schedule, job_id, machine_order)) {
                ++ reallocations;
                improved = true;
            }
        }


        // swap.
        for (const JobID job_id : jobs) {
            if (capped || (exec_time.get_time_us() >= time_cap_us)) {
                capped = true;
                break;
            }

            std::shuffle(machine_order.begin(), machine_order.end(), rng.rng_);

            if (swap_first_(decoder, schedule, job_id, machine_order, rank)) {
                ++ swaps;
                improved = true;
            }
        }


        // a whole pass without improving means a local optimum on both.
        local_optimum = (! capped) && (! improved);
    }


    best_schedule = schedule;
    const uint64_t elapsed_us = exec_time.get_time_us();

    if (log_) {
        murser_log(INFO, "LS: " HLOG_FMT_UINT64 " passes, " HLOG_FMT_UINT64 " reallocations, " HLOG_FMT_UINT64 " swaps; "
            HLOG_FMT_STRING ". Elapsed: " HLOG_FMT_NUMBER("%.03lf") " [s].",
            passes, reallocations, swaps, local_optimum ? "local optimum" : "time cap",
            ((double) elapsed_us) / 1.0e6);
    }


    return MURSER::ExecutionStats {
        .execution_id   = 0u,
        .problem        = problem,
        .parameters     = parameters,
        .context        = execution_context,
        .solution       = best_schedule,
        .instance       = instance,

        .execution_time_us  = elapsed_us,
        .repair_count       = 0u,

        .pt = {
            .sol_index = 0u,
        },

        .ls = {
            .passes         = passes,
            .reallocations  = reallocations,
            .swaps          = swaps,
            .local_optimum  = local_optimum,
            .time_cap_sec   = time_cap_sec,
        },
    };
}
