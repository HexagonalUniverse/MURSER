/**
 *  @file       <MURSER/problem.cpp>
 *  @brief		Defines the MURSER problem, on the sequence variant.
 *  @details    Orchestrates it all...
 *  @date       August 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 40, 100, 150 }
#define HLOG_MODULE_NAME    "Problem"
#include "murser-problem.hpp"
using namespace MURSER;



/*
 *
 *  Problem base methods
 *
 */

MURSER_Problem::MURSER_Problem(MURSER::ProblemParameters problem_parameters) :
    param(problem_parameters),
    rng(param.seed, 1u, 1u)
{
    log_ = param.log;
}


/**
 *  @brief      Makespan's scale from the data alone. It's the latest released job's release, plus its average processing
 *              and its average setup from the other jobs.
 *  @return     0 without any job or machine.
 */
static double makespan_estimate_(const MURSER::Instance & instance)
{
    if ((instance.job_qtt < 1u) || (instance.machine_qtt == 0u)) {
        return 0.0;
    }

    uint32_t latest_job = 0u;
    for (uint32_t job_id = 0u; job_id < instance.job_qtt; ++ job_id) {
        if (instance.release_times[job_id] > instance.release_times[latest_job]) {
            latest_job = job_id;
        }
    }

    double ptime_sum    = 0.0;
    double stsd_sum     = 0.0;

    for (uint32_t machine_id = 0u; machine_id < instance.machine_qtt; ++ machine_id) {
        ptime_sum += (double) instance.processing_times[latest_job][machine_id];

        for (uint32_t last_job_id = 0u; last_job_id < instance.job_qtt; ++ last_job_id) {
            if (last_job_id != latest_job) {
                stsd_sum += (double) instance.setup_times[machine_id][last_job_id][latest_job];
            }
        }
    }

    const double machine_qtt    = (double) instance.machine_qtt;
    const double other_job_qtt  = (double) (instance.job_qtt - 1u);

    const double ptime_avg  = ptime_sum / machine_qtt;
    const double stsd_avg   = (other_job_qtt > 0.0) ? (stsd_sum / (machine_qtt * other_job_qtt)) : 0.0;

    return (double) instance.release_times[latest_job] + ptime_avg + stsd_avg;
}


void MURSER::Problem::load_instance(std::string & instance_filename)
{
    const int read_rc = MURSER::read_instance_from_li2025(instance_filename.c_str(), instance);
    if (read_rc != 0) {
        throw hlog::exception("Couldn't parse file data.");
    }

    rng.job_qtt = instance.job_qtt;
    rng.machine_qtt = instance.machine_qtt;

    // resource penalty on the instance's scale.
    const double makespan_estimate = makespan_estimate_(instance);
    instance.resc_penalty = param.resc_penalty_weight * makespan_estimate;

    // auxiliary term, with LSE's exponent on the same scale.
    instance.eval_aux       = param.eval_aux;
    instance.eval_weight    = param.eval_weight;
    instance.eval_beta      = param.eval_lse_beta;
    instance.eval_scale     = std::max(1.0, makespan_estimate);
    murser_log(DEBUG, "Resource penalty: " HLOG_FMT_DOUBLE " (makespan's estimate: " HLOG_FMT_DOUBLE ").",
               instance.resc_penalty, makespan_estimate);
}


void MURSER::Problem::init_replicas(uint32_t replica_count, bool track)
{
    // seed -> `replica_count` seeds.
    // it is said that seed_seq's mixing is fixed by the standard, so this is reproducible across platforms.
    // The base seed is the problem seed.
    std::seed_seq seed_sequence { rng.seed };
    std::vector<uint32_t> replica_seeds(replica_count);
    seed_sequence.generate(replica_seeds.begin(), replica_seeds.end());

    // resetting just in case...
    states.clear();
    states.reserve(replica_count);

    for (uint32_t replica_id = 0u; replica_id < replica_count; ++ replica_id) {
        states.emplace_back(
            replica_id,
            MURSER::RNG(replica_seeds[replica_id], instance.machine_qtt, instance.job_qtt),
            MURSER::ScheduleDecoder(instance),
            param.heuristics.nhs_mask,
            track
            );
    }

    for (auto & replica : states) {
        replica.log_ = log_; // inhering logging characteristics.

        NHS_Weights & weights   = replica.nhs.get_weights();
        weights.reward_best     = param.heuristics.nhs_reward_best;
        weights.reward_improved = param.heuristics.nhs_reward_improved;
        weights.reward_accepted = param.heuristics.nhs_reward_accepted;
        weights.penalty_rejected    = param.heuristics.nhs_penalty_rejected;
        weights.penalty_discarded   = param.heuristics.nhs_penalty_discarded;
        weights.penalty_no_move     = param.heuristics.nhs_penalty_no_move;
        weights.update_period   = param.heuristics.nhs_update_period;
    }

    murser_log(DEBUG, "Initialized " HLOG_FMT_UINT " replicas.", replica_count);
}





/*
 *
 *  Overriding stuff...
 *
 */

void MURSER::Problem::inform_rejected(uint32_t replica_id, const MURSER::Schedule & rejected_solution)
{
    // no business with the rejected solution for instance...
    (void) rejected_solution;


    auto & replica = states.at(replica_id);
    replica.nhs.inform(NHS_Outcome::REJECTED);

    // tracking only. the step's registry holds the rejected proposal, while the replica stays on its current solution.
    // registry_count_ == 0 means the last track() call pushed that registry.
    auto & stats = replica.stats;
    if (stats.track_ && (stats.registry_count_ == 0llu) && (! stats.registries.empty())) {
        stats.registries.back() = stats.current_registry;
    }
}


/*
 *
 *  Construction
 *
 */

#define REPLICA_FMT     "(R" HLOG_FMT_UID ")"


Schedule MURSER::Problem::construction(uint32_t replica_id)
{
    /*
     *  Processing pipeline: build -> repair.
     *  May raise on not being able to repair.
     *
     *  Dispatch it accordingly to the replica.
     */


    auto & replica = states.at(replica_id);
    Schedule solution = replica.construct(instance, param.heuristics);

    if (param.repair && (! solution.is_valid())) {
        murser_log(WARNING, REPLICA_FMT " Constructed an invalid solution: " HLOG_FMT_UID ". Makespan = " HLOG_FMT_UINT " [T], with %.02f%% of resc. usage",
            (size_t) replica_id,
            (size_t) solution.solution_id, solution.makespan, 100.0 * solution.resource_ratio);

    }


    // The solution built can be inviable.
    // Attempting to repair it.
    if (param.repair && (! replica.repair(instance, param.heuristics, solution))) {
        // Couldn't repair the solution!
        murser_log(ERROR, "Couldn't repare the initial solution! Inviable instance? "
                   "Eval = " HLOG_FMT_DOUBLE ", waste: " HLOG_FMT_UINT, solution.evalSol, solution.resource_consumption);

        if (param.throw_on_failed_repair) {
            throw hlog::exception("INVIABLE INSTANCE?");
        }
    }

    // no repair stage, so the solution stays as built.
    if (! param.repair) {
        replica.stats.after_repair = solution;
    }

    replica.stats.best_schedule     = solution;
    replica.stats.best_elapsed_us_  = clock_.get_time_us();
    return solution;
}





/*
 *
 *  Neighbor
 *
 */

Schedule MURSER_Problem::neighbor(const Schedule & solution, uint32_t replica_id)
{
    auto & replica = states.at(replica_id);
    const uint32_t structure_index = replica.nhs.sample();

    const double best_eval = replica.stats.best_schedule.evalSol;
    Schedule neighbor_schedule = replica.neighbor(solution, structure_index, param.discard);

    // a new best on the replica, and when it came.
    if (replica.stats.best_schedule.evalSol < best_eval) {
        replica.stats.best_elapsed_us_ = clock_.get_time_us();
    }

    return neighbor_schedule;
}
