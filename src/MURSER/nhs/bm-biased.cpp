/**
 *  @file       <MURSER/nhs/bm-biased.cpp>
 *  @brief      The @ref BM_BiasedTransfer movement and its @ref BiasedRepairWeights.
 *  @date       October 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 40, 150, 100 }
#define HLOG_MODULE_NAME    "NHS-BM-B"
#include "../murser-problem.hpp"
using namespace MURSER;


#include <PTAPI/ExecTime.hpp>


#if REGISTER_REPAIR

/*
 *
 *  Registering
 *
 */


template <typename Float>
static inline void
write_repair_scores_(const std::vector<Float> & job_scores, const std::vector<Float> & machine_scores, std::vector<Float> & index_scores, const char * filename)
{
    std::ofstream file(filename);

    file << "Job scores" << std::endl;

    for (const auto & score : job_scores) {
        file << score << " ";
    }

    file << std::endl << "Machine scores" << std::endl;

    for (const auto & score : machine_scores) {
        file << score << " ";
    }

    file << std::endl << "Index scores" << std::endl;

    for (const auto & score : index_scores) {
        file << score << " ";
    }

    file << std::endl;
}
#endif


void BiasedRepairWeights::read(std::istream & stream)
{
    int combination;

    stream >> combination;
    if ((! stream) || (combination < 0) || (combination > 1)) {
        throw std::runtime_error("Invalid job selection combination");
    }
    job_selection.combination =
        static_cast<Combination>(combination);

    stream >> job_selection.w_option
           >> job_selection.w_execution
           >> job_selection.w_resource;

    stream >> combination;
    if (! stream || combination < 0 || combination > 1) {
        throw std::runtime_error("Invalid machine selection combination");
    }
    machine_selection.combination =
        static_cast<Combination>(combination);

    stream >> machine_selection.w_execution
           >> machine_selection.w_resource
           >> machine_selection.w_workload
           >> machine_selection.w_density
           >> machine_selection.w_span
           >> machine_selection.w_load;

    stream >> combination;
    if ((! stream) || (combination < 0) || (combination > 1)) {
        throw std::runtime_error("Invalid index selection combination");
    }

    index_selection.combination =
        static_cast<Combination>(combination);

    stream  >> index_selection.w_release
            >> index_selection.w_start
            >> index_selection.w_idle_occupation
            >> index_selection.w_insertion_idle
            >> index_selection.w_insert;

    if (! stream) {
        throw std::runtime_error("Failed to read repair weights");
    }
}


//  Could be a linear combination.
//  Geometric distribution: multiplicative trade-off, rather than additive compensation. In other words,
//  one criteria won't compensate another in that way. It is advantageous if each factor is a simultaneous
//  desirable property...
// @TODO raise
template <typename FloatType = float>
[[nodiscard]] static inline FloatType
combine_factors(const uint32_t count, const FloatType * const __restrict weights, const FloatType * __restrict values, const Combination combination_type)
{
    FloatType S = FloatType(0);

    switch (combination_type ){
    case Combination::Arithmetic:
        for (uint32_t index = 0u; index < count; ++ index) {
            S += weights[index] * values[index];
        }

        return S;


    case Combination::Geometric:
        S = 1.0f;

        for (uint32_t index = 0; index < count; ++ index) {

            S *= std::pow(values[index], weights[index]);
        }

        return S;

    default: return FloatType(0);
    }
}


template <typename Float> static inline Float
score_linear(Float x)
{
    return x;
}


template <typename Float> static inline Float
score_exponential(Float x, Float k = Float(1))
{
    constexpr Float eps = Float(1e-6);
    const Float denom = Float(1) - std::exp( - k );

    if (std::abs(denom) < eps) {
        return x;
    }

    return (Float(1) - std::exp( - k * x )) / denom;
}


/**
 *  @brief      Sequence- (and machine-) dependent setup times delta.
 *  @details    Upon the inclusion of `selected_job` between [ previous_job_id , current_job_id ], what is the
 *              difference in the setup times?
 * @tparam      RType   Return type.
 */
template <typename RType>
static inline __attribute__((always_inline))
RType compute_stsd_delta_(const JobID & previous_job_id, const JobID & current_job_id, const JobID & selected_job, const MURSER_Instance & instance, const MachineID machine_id) {
    return
        //  Setup cost after insertion
        (RType) (instance.setup(machine_id, previous_job_id, selected_job) + instance.setup(machine_id, selected_job, current_job_id)) -

         // Original cost.
        (RType) instance.setup(machine_id, previous_job_id, current_job_id);
}


/*
 *
 *  Biased random selection.
 *  Strategy: Bias the random sampling, acting sort like a combination of the random and greedy ones.
 *
 */

MURSER::BM_BiasedTransfer::BM_BiasedTransfer(MURSER::RNG & rng_, const MURSER::ScheduleDecoder & decoder_, const BiasedRepairWeights & weights_) :
    MURSER::BM_Movement(rng_, decoder_),
    weights(weights_),

    job_decision({ + Float(1) }),
    machine_decision({ + Float(1) }),
    index_decision({ + Float(1) })
{

}


void MURSER::BM_BiasedTransfer::load(const MURSER::Instance & instance)
{
    const uint32_t job_qtt      = instance.job_qtt;
    const uint32_t machine_qtt  = instance.machine_qtt;

    // Inserting all jobs...
    jobs.assign(job_qtt, JobID(0));
    std::iota(jobs.begin(), jobs.end(), JobID(0));

    jobs_score.assign(job_qtt, Float(0));
    machines_score.assign(machine_qtt, Float(0));

    // the positions: [0, n].
    indices_score.assign(job_qtt + 1u, Float(0));

    loaded_instance = true;
}


bool MURSER::BM_BiasedTransfer::select(
    const Schedule & solution, const MURSER_Instance & instance,
    RepairMove & move)
{
    if (! loaded_instance) {
        // lazy evaluation on the instance...
        load(instance);
    }

    // @TODO PONDER
    constexpr Float horizon_plan_min = 1.0f;
    time_scale = std::max(horizon_plan_min, (Float) solution.makespan);

    return MURSER::BM_Movement::select(solution, instance, move);
}


/** Samples a job ID. */
JobID MURSER::BM_BiasedTransfer::sample_job(const Schedule & solution, const MURSER_Instance & instance)
{
    // First pass: metrics overall stats.
    uint32_t bm_size_min = UINT32_MAX;

    // tracks if there is a job with a better machine other than the last chosen one.
    bool other_job = false;

    for (JobID job_id_ : jobs) {
        const uint32_t size = (uint32_t) control.better_machines.at(job_id_).size();

        if ((size > 0u) && (size < bm_size_min)) {
            bm_size_min = size;
        }

        if ((size > 0u) && (job_id_ != last_chosen_job)) {
            other_job = true;
        }
    }

    // A job with a possible transition. The last chosen one only if it is the only one left,
    // else the repair would stop with moves still available.
    const auto is_candidate = [&](const JobID job_id_) -> bool {
        return (! control.better_machines.at(job_id_).empty()) && ((! other_job) || (job_id_ != last_chosen_job));
    };

    const Resource max_rate = * std::max_element(instance.resc_rates.begin(), instance.resc_rates.end());


    // tracks if there is at least one job with a better machine.
    bool at_least_one_job = false;

    // tracks if there at least one job with non-zero score.
    bool nonzero = false;

    // Second pass: actually calculating the score by the underlying factors.
    for (JobID job_id_ : jobs) {

        if (! is_candidate(job_id_)) {
            // Ignore those jobs that have no possible transition...
            jobs_score[job_id_] = Float(0);
            continue;
        }


        const MachineID current_machine_id  = control.inverse_sequences.at(job_id_);
        const uint32_t  current_index       = control.inverse_indexes.at(job_id_);
        const JobID     current_previous    = (current_index == 0u) ? NULL_JOB : solution.machines.at(current_machine_id).sequence.at(current_index - 1u);
        const Float stsd    = (Float) instance.setup(current_machine_id, current_previous, job_id_);
        const Float ptime   = (Float) instance.processing_times.at(job_id_).at(current_machine_id);


        //  [Option factor]
        //  Inverse of how many options (better machines) the job has.
        //  In effect, jobs with fewer transference options will tend to be selected more.
        //  = bs_min / bs
        const Float options = control.better_machines.at(job_id_).empty() ? Float(1) : (Float) control.better_machines.at(job_id_).size();
        const Float option_factor = score_linear((Float) bm_size_min / options );
        hlog_assert(option_factor <= Float(1));


        //  [Execution factor]
        //  If currently the job takes too much time, it rather be transited to another machine!
        //  = (sik + pik) / T
        //  k = - 1.8 s.t. if the ratio is at least ~70% the factor is bigger than 50%.
        const Float time_taken = stsd + ptime;
        const Float execution_factor = score_exponential( time_taken / time_scale, Float(-1.8) );
        hlog_assert(execution_factor <= Float(1));


        //  [Resource factor]
        //  If currently it consumes too much resource, it rather be selected first.
        //  = (pij / T) * li
        //  k = - 0.8 s.t. if the ratio at least 60% the factor is bigger than 50%.
        const Float resource_consumption = (Float) (ptime * instance.resc_rates.at(current_machine_id));
        const Float resc_factor = score_exponential( resource_consumption / (time_scale * (Float) max_rate), Float(- 0.8) );
        hlog_assert(resc_factor <= Float(1));


        //  Combining the score.
        const Float factors[] = { option_factor, execution_factor, resc_factor };
        const uint32_t factor_count = sizeof(factors) / sizeof(factors[0]);
        const Float score = combine_factors<Float>(factor_count, (Float *) &weights.job_selection.w_option, /* hacky stuff... */ factors, weights.job_selection.combination);

        jobs_score[job_id_] = score;
        at_least_one_job = true;

        if (! nonzero) {
            nonzero = score > Float(0);
        }
    }


    if (! at_least_one_job) {
        // Then there's no job with at least one better machine!
        return NULL_JOB;
    }

    if (! nonzero) {
        // If everyone is zero then no one is zero: alike among the candidates.
        for (JobID job_id_ : jobs) {
            jobs_score[job_id_] = is_candidate(job_id_) ? Float(1) : Float(0);
        }
    }


    //  The random experiment.
    job_decision.set(jobs_score.begin(), jobs_score.end());
    const uint32_t selected_job_index = job_decision(rng);

    // The job.
    last_chosen_job = selected_job_index;
    return last_chosen_job;
}


/** Samples a machine ID. */
MachineID MURSER::BM_BiasedTransfer::sample_machine(const Schedule & schedule, const MURSER_Instance & instance, const JobID selected_job)
{
    // random version, in case needed...
    //return rng.uint32() % instance.machine_qtt;

    std::fill(machines_score.begin(), machines_score.end(), Float(0));

    //const Float max_rate = (Float) * std::max_element(instance.resc_rates.begin(), instance.resc_rates.end());
    const Float max_ptime = (Float) * std::max_element(instance.processing_times.at(selected_job).begin(), instance.processing_times.at(selected_job).end());

    const MachineID current_machine = control.inverse_sequences.at(selected_job);
    const Float current_consumption = (Float) instance.resc_rates.at(current_machine) * (Float) instance.processing_times.at(selected_job).at(current_machine);

    Float max_scheduled = Float(1);
    Float min_scheduled = (Float) instance.job_qtt;

    std::vector<Float> resc_deltas(instance.machine_qtt, Float(0));
    for (const MachineID & machine_id : control.better_machines.at(selected_job)) {
        const Float ptime = (Float) instance.processing_times.at(selected_job).at(machine_id);
        const Float resc_rate = instance.resc_rates.at(machine_id);

        // always bigger than 0!
        resc_deltas[machine_id] = current_consumption - resc_rate * ptime;

        const Float scheduled = (Float) schedule.machines.at(machine_id).allocated;
        max_scheduled = std::max(max_scheduled, scheduled);
        min_scheduled = std::min(min_scheduled, scheduled);
    }

    const Float resc_delta_max = * std::max_element(resc_deltas.begin(), resc_deltas.end());


    //  The score of each machine is calculated out off a bunch of individual factors.
    //  These factors qualifies the machine or the insertion.
    //  They're organized in order of an arbitrary order of relevance.

    uint32_t machine_index = 0u;

    bool nonzero = false;

    for (const MachineID & machine_id : control.better_machines.at(selected_job)) {

        const MachineStatistics stats = decoder.stats(schedule, machine_id);
        const Float ct = std::max(Float(1), (Float) stats.completion_time);
        const Float ptime = (Float) instance.processing_times.at(selected_job).at(machine_id);
        //const Float resc_rate = instance.resc_rates.at(machine_id);

        //  Almost all the factors below as low as possible.
        //  Inverse exponential of the negative is used for them in order to reflect that.

        //  [Execution factor]
        //  It is desirable a lower processing time on that machine.
        //  = exp( - pij / T )
        const Float execution_factor = score_exponential( Float(1) - (ptime / max_ptime), Float(1) );
        hlog_assert((Float(0) <= execution_factor) && (execution_factor <= Float(1)));


        //  [Resource factor]
        //  Since it is a repair operation, as few resources it takes the better is the machine.
        //  = exp( - Delta U )
        const Float resource_factor = score_exponential( + resc_deltas[machine_id] / resc_delta_max, Float(1) );
        hlog_assert((Float(0) <= resource_factor) && (resource_factor <= Float(1)));

        //  other resource factor approach...
        //const Float resource_consumption = (resc_rate / max_rate) * (ptime / max_ptime); // ratio from the total possible!
        //const Float resource_factor2 = score_exponential( Float(1) - resource_consumption, Float(- 4) );
        //(void) resource_factor2;


        //  [Workload factor]
        //  Better choose machine which workload (defined as the total occupied time) is lower to schedule the job.
        //  = exp( - (A + S) / T )
        const Float workload = (Float) (stats.active_time + stats.total_setup_time);
        const Float workload_factor = score_exponential( Float(1) - workload / time_scale, Float(1) );
        hlog_assert(workload_factor <= Float(1));


        //  [Density factor]
        //  As full as the machine is, the better.
        //  Therefore, machines with fewer density may be chosen more often in an attempt to fix them.
        //  = exp( - W / C )
        const Float density = workload / (Float) ct;
        const Float density_factor = score_exponential( Float(1) - density, Float(1) );
        hlog_assert(density_factor <= Float(1));


        //  [Span factor]
        //  Only tweaks on the machine's that define the makespan have a chance of improving it.
        //  Currently, we're trying to insert a job into a machine, so we better not increase it.
        //  For that reason, we tend to chose the machine with the least span as possible.
        //  = exp( - C / Cmax )
        const Float span = ct / (Float) schedule.makespan;
        const Float span_factor = score_exponential( Float(1) - span, Float(1) );
        hlog_assert(span_factor <= Float(1));


        // Setup burden could tell us how much of the machine's
        //  const Float setup_burden = (Float) stats.total_setup_time / workload;

        //  [Balance factor]
        //  In principle, it is better to have the jobs more spread out rather than concentrated on few machines.
        const Float balance = (Float) stats.scheduled_jobs / (Float) instance.job_qtt;
        const Float balance_factor = score_exponential( Float(1) - balance, Float(- 4) );
        hlog_assert(balance_factor <= Float(1));


        //  Combining the factors into the score.
        const Float factors[] = { execution_factor, resource_factor, workload_factor, density_factor, span_factor, balance_factor, };
        const uint32_t factor_count = sizeof(factors) / sizeof(factors[0]);
        Float score = combine_factors<Float>(factor_count, (Float *) &weights.machine_selection.w_execution, /* hacky stuff... */ factors, weights.machine_selection.combination);


        // Penalizing the score for repetition.
        if (last_chosen_machine == machine_id) {
            score *= eps;
        }


        machines_score[machine_index ++] = score;
        //hlog_trace("M" HLOG_FMT_UINT ": " HLOG_FMT_FLOAT ".", machine_id, score);

        if (! nonzero) {
            nonzero = score > Float(0);
        }
    }


    if (! nonzero) {
        // If everyone is zero then no one is zero.
        std::fill(machines_score.begin(), machines_score.begin() + machine_index, Float(1));
    }


    //  The random experiment.
    //machine_decision.set(machines_score.begin(), machines_score.end());
    machine_decision.set(machines_score.begin(), machines_score.begin() + machine_index);
    last_chosen_machine = control.better_machines.at(selected_job).at(machine_decision(rng));
    return last_chosen_machine;
}


/** Samples a machine's position (index). */
uint32_t MURSER::BM_BiasedTransfer::sample_index(const Schedule & schedule, const MURSER_Instance & instance, const JobID selected_job, const MachineID selected_machine_id)
{
    const MachineProperties & selected_machine = schedule.machines.at(selected_machine_id);
    const auto & machine_seq = selected_machine.sequence;
    hlog_assert(selected_machine.machine_id == selected_machine_id);
    //return rng.uint32() % (selected_machine.allocated + 1u);

    std::fill(indices_score.begin(), indices_score.end(), Float(0));

    // for which we'll need it over and over...
    const Float float_release = (Float) instance.release_times.at(selected_job);
    const Float ptime = (Float) instance.processing_times.at(selected_job).at(selected_machine_id);

    // Tracks the previous completion time (not including `current_job_id`)
    Time ct             = Time(0);
    JobID last_job_id   = NULL_JOB;

    bool nonzero = false;

    for (uint32_t index = 0u; index <= selected_machine.allocated; ++ index) {
        // none past the end.
        JobID current_job_id    = NULL_JOB;
        Time current_release    = Time(0);
        Time current_taken_time = Time(0);
        Time ct_next = ct;
        Time start_next = ct;


        if (index < selected_machine.allocated) {
            current_job_id  = machine_seq.at(index);
            current_release = instance.release_times.at(current_job_id);

            current_taken_time = instance.setup(selected_machine_id, last_job_id, current_job_id) + instance.processing_times.at(current_job_id).at(selected_machine_id); // execution time of now
            start_next = std::max(ct_next, current_release);
            ct_next = start_next  + current_taken_time;
        }


        // Simulating insertion at this position...
        const Float start_time          = std::max((Float) ct, float_release); // post-insertion...
        const Float insert_ct           = start_time + ptime + (Float) instance.setup(selected_machine_id, last_job_id, selected_job);


        //  [Release factor]
        //  It is better to select positions in which the release don't disturb the schedule too much...
        //  If inserting after the job's release: great.
        //  If not, as much sooner to the job release the better it is.
        //  = exp( - (t - r) / T )
        //  k = -3 s.t. if the ratio is at least 21% then <= 50%.
        const Float release_coefficient = (start_time - float_release) / time_scale;
        const Float release_factor = score_exponential( Float(1) - release_coefficient, Float(- 3) );
        hlog_assert(release_factor <= Float(1));


        //  [Start factor]
        //  (t' - t) > 0    => taking more time to start than before.
        //  (t' - t) <= 0   => economical.
        const Float delta_start = start_time - start_next;
        const Float delta_start_factor = score_exponential( Float(1) - std::max(Float(0), delta_start) / time_scale, Float(- 6) ); // @TODO this currently lack creativity in normalization!


        //  [Idle occupation factor]
        //  We prefer positions in which the insertion can absorb the current idle time, if any.
        //  = 0 if can't use any, and = 1 if can all of it.
        //  = idle occupation ratio
        const Float current_idle_time   = std::max(Float(0),  (Float) start_next - (Float) ct);
        const Float filled_idle_time    = std::max(Float(0), (Float) (ct + current_idle_time) - (Float) start_time);
        //const Float idle_factor = std::max(Float(0), std::min((Float) (ct_next - float_release), current_idle_time) ) / current_idle_time;
        const Float idle_occupation_factor = (current_idle_time > Float(0)) ?
            score_exponential( filled_idle_time / current_idle_time, Float(1) ) :
            Float(1); // @TODO penalty for actually doing the opposite?
        hlog_assert(idle_occupation_factor <= Float(1));


        //  [Resulting idle time]
        //  Idle time after insertion: we will it to be as low as possible.
        //  = exp( - ( idle time before + idle time after ) )
        const Float idle_time_before    = start_time - (Float) ct;
        const Float idle_time_after     = std::max(insert_ct, (Float) current_release) - insert_ct;
        const Float resulting_idle_factor = score_exponential( Float(1) - (idle_time_before + idle_time_after ) / time_scale, Float(- 6.0) );
        //const Float idle_time = std::max(Float(0), next_start_time - insert_ct);


        //  [Incremental setup time]
        //  It is better favoring insertions into which the total STSD is lower.
        //  = exp( - delta stsd / T )

        // Increase in the STSD time.
        const Float stsd_delta = (index < selected_machine.allocated) ?
            compute_stsd_delta_<Float>(last_job_id, current_job_id, selected_job, instance, selected_machine_id) :
            (Float) instance.setup(selected_machine_id, last_job_id, selected_job);

        // normalizing by STSD min-max... it is better than by the time-scale, while not having to precompute all the STSD delta before.
        const Float stsd_max = (Float) instance.meta.stsd_max;
        const Float stsd_delta_normalized = (stsd_delta + stsd_max) / (Float(3) * stsd_max);
        hlog_assert((Float(0) <= stsd_delta_normalized) && (stsd_delta_normalized <= Float(1)));

        const Float stsd_factor = score_exponential(Float(1) - stsd_delta_normalized, Float(1) );
        if (stsd_factor > Float(1)) {

            hlog_error(HLOG_FMT_DOUBLE, stsd_factor);
        }
        hlog_assert((Float(0) <= stsd_factor) && (stsd_factor <= Float(1)));


        //  [Incremental completion time]
        //const Float ct_factor = Float(1); (void) ct_factor;

        //  Combining the factors into the score.
        const Float factors[] = { release_factor, delta_start_factor, idle_occupation_factor, resulting_idle_factor, stsd_factor, };

        if (0) {
            hlog_debug("(index: " HLOG_FMT_UINT ") R: " HLOG_FMT_DOUBLE ", DS: " HLOG_FMT_DOUBLE ", IO: " HLOG_FMT_DOUBLE ", IF: " HLOG_FMT_DOUBLE ", STSD: " HLOG_FMT_DOUBLE ". "
                "(Delta t = " HLOG_FMT_DOUBLE ", Delta stsd = " HLOG_FMT_DOUBLE ")",
                index, release_factor, delta_start_factor, idle_occupation_factor, resulting_idle_factor, stsd_factor,
                delta_start, stsd_delta);
        }

        const uint32_t factor_count = sizeof(factors) / sizeof(factors[0]);
        const Float score = combine_factors<Float>(factor_count, (Float *) &weights.index_selection.w_release, /* hacky stuff... */ factors, weights.index_selection.combination);

        indices_score[index] = score;
        //hlog_trace("I" HLOG_FMT_UINT ": " HLOG_FMT_FLOAT ". (delta = %f)", index, index_score, stsd_delta);


        ct = ct_next;
        last_job_id = current_job_id;

        if (! nonzero) {
            nonzero = score > Float(0);
        }
    }


    const auto stats = decoder.stats(schedule, selected_machine_id);
    hlog_assert(stats.completion_time == selected_machine.completion_time);
    hlog_assert(ct == stats.completion_time);

    if (! nonzero) {
        // If everyone is zero then no one is zero.
        std::fill(indices_score.begin(), indices_score.begin() + selected_machine.allocated + 1u, Float(1));
    }

    index_decision.set(indices_score.begin(), indices_score.end());
    return index_decision(rng);
}
