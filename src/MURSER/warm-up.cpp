/**
 *  @file       <MURSER/warm-up.cpp>
 *  @brief		PT's warm-up, which sets the final temperature from sampled transitions (Ben-Ameur, 2004).
 *  @date       October 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 40, 150, 100 }
#define HLOG_MODULE_NAME    "Warm-up"
#include "solve/solver.hpp"


static constexpr bool log_ = true;


#include <algorithm>
#include <atomic>
#include <cmath>
#include <system_error> // for the exception std::thread's constructor throws when unable to start the thread.
#include <thread>
#include <PTAPI/ExecTime.hpp>


/** A positive transition's energies, before (min) and after (max) it. */
struct positive_transition {
    double min = 0.0;
    double max = 0.0;
};


/**
 *  @brief      Logarithm of the acceptance probability \chi(T), equation (5).
 *  @details    Each sum is shifted by its least energy, else e^{-E / T} underflows for any reasonable makespan.
 *              Both sums are then >= 1 (there's an e^0 term in each).
 */
static double log_chi_(const std::vector<positive_transition> & transitions, const uint32_t sample_qtt,
                       const positive_transition & least, const double temperature)
{
    double sum_min = 0.0;
    double sum_max = 0.0;

    for (uint32_t t = 0u; t < sample_qtt; ++ t) {
        sum_min += std::exp(- (transitions[t].min - least.min) / temperature);
        sum_max += std::exp(- (transitions[t].max - least.max) / temperature);
    }

    return (- (least.max - least.min) / temperature) + std::log(sum_max) - std::log(sum_min);
}


/**
 *  @brief      Step #1 for a single sample. Tries up to `attempts_max` times for a positive transition.
 *  @details    Owns a replica of its own, built in here from `random_seed` alone, so the sample doesn't depend on which
 *              thread runs it, nor on the samples before. Neighbors are generated just as in PT, by the replica's own
 *              structures (@ref nhs_build_mvops), and the actual replicas are left untouched so that their RNG are
 *              not messed up with.
 *
 *  @param      attempts    How many attempts it took.
 *  @return     If a positive transition was sampled onto `transition`.
 */
static bool sample_positive_transition_(
    const MURSER::Instance & instance,
    const MURSER::HeuristicsParameters & heuristics_parameters,
    const uint32_t random_seed,
    const uint32_t attempts_max,
    positive_transition & transition,
    uint32_t & attempts)
{
    // replica's ID being odd it will always construct at random, thought the construction parameters also reinforce that.
    MURSER::ReplicaState replica(UINT32_MAX, MURSER::RNG(random_seed, instance.machine_qtt, instance.job_qtt),
                                 MURSER::ScheduleDecoder(instance), heuristics_parameters.nhs_mask, false);
    replica.log_ = false; // silenced!

    MURSER::Constructive_Random constructive(replica.rng);

    attempts = 0u;

    for (uint32_t attempt = 0u; attempt < attempts_max; ++ attempt) {
        attempts = attempt + 1u;

        // sampling a random state, as constructed (not repaired, since it'd bias the states)...
        const MURSER::Schedule state = constructive(instance);

        // ... and then a neighbor of it.
        // when discarding, an invalid one comes back as `state` itself, so it isn't positive.
        const MURSER::Schedule neighbor = replica.neighbor(state, replica.nhs.sample());

        // only the positive ones, and finite, else the equations break down...
        if (std::isfinite(state.evalSol) && std::isfinite(neighbor.evalSol) && (neighbor > state)) {

            transition = positive_transition{
                .min = state.evalSol,
                .max = neighbor.evalSol,
            };

            return true;
        }

    }

    // couldn't sample one...
    return false;
}


/**
 *  @brief      Step #1, sampling the positive transitions onto `transitions`.
 *  @details    One seed per sample, drawn in order. The threads take the next sample off a shared counter and
 *              write it to its own slot. So the result is the same for any thread count. Gathered at the front, in
 *              sample order, afterwards.
 *
 *  @param      thread_qtt_max      At most this many threads, the caller's included, and never more than
 *                                  `param.sample_count`.
 *  @param      transitions         Caller's buffer, of at least `param.sample_count` elements.
 *  @return     How many positive transitions were sampled, or 0 if any thread failed.
 */
static uint32_t sample_positive_transitions_(
    MURSER::Problem & problem,
    const MURSER::PT_WarmUpParameters & param,
    const uint32_t thread_qtt_max,
    std::vector<positive_transition> & transitions)
{
    PTAPI::ExecTime sampling_time;

    const uint32_t thread_qtt = std::max(1u, std::min(thread_qtt_max, param.sample_count));

    const MURSER::Instance & instance = problem.get_instance();

    const auto & problem_parameters = problem.get_parameters();

    const MURSER::HeuristicsParameters heuristics_parameters = {
        .gr_alpha           = problem_parameters.heuristics.gr_alpha,
        .cs_alternate       = false,
        .cs_first_greedy    = false,
        .biased_weights     = problem_parameters.heuristics.biased_weights,
        .repair_method      = problem_parameters.heuristics.repair_method,
        .nhs_mask           = problem_parameters.heuristics.nhs_mask,
    };

    // one seed per sample, drawn in order, so the samples don't depend on the thread count.
    std::vector<uint32_t> seeds(param.sample_count, 0u);
    for (uint32_t sample_index = 0u; sample_index < param.sample_count; ++ sample_index) {
        seeds[sample_index] = problem.get_rng().uint32();
    }


    // per sample.
    // uint8_t, not bool, since std::vector<bool> packs bits and two threads couldn't write apart elements.
    std::vector<uint8_t>    sampled(param.sample_count, 0u);
    std::vector<uint32_t>   attempts(param.sample_count, 0u);

    std::atomic<uint32_t>   next_sample { 0u };
    std::atomic<bool>       failed { false };

    // takes the next sample until none is left.
    const auto work = [&](void) -> void {
        try {
            for (uint32_t sample_index = next_sample ++; sample_index < param.sample_count; sample_index = next_sample ++) {
                sampled[sample_index] = sample_positive_transition_(instance, heuristics_parameters, seeds[sample_index],
                    param.attempts_per_sample, transitions[sample_index], attempts[sample_index]) ? 1u : 0u;
            }

        } catch (const std::exception & e) {
            // else std::terminate.
            // A lost sample would make the result depend on the run, so it all fails.
            (void) e;
            failed = true;
        }
    };


    // the caller works too, so a thread that can't be spawned only costs parallelism.
    std::vector<std::thread> threads;
    threads.reserve(thread_qtt - 1u);

    for (uint32_t thread_index = 1u; thread_index < thread_qtt; ++ thread_index) {
        try {
            threads.emplace_back(work);

        } catch (const std::system_error & e) {
            (void) e;
            break;
        }
    }

    work();

    for (std::thread & thread : threads) {
        thread.join();
    }

    if (failed) {
        murser_log(ERROR, "A sampling thread failed.");
        return 0u;
    }


    // gathering at the front, in sample order.
    // forward is safe, since the destination is never ahead of the source (it may coincide).
    uint32_t sample_qtt         = 0u;
    uint64_t attempts_total     = 0llu;

    for (uint32_t sample_index = 0u; sample_index < param.sample_count; ++ sample_index) {
        attempts_total += attempts[sample_index];

        if (sampled[sample_index] != 0u) {
            transitions[sample_qtt ++] = transitions[sample_index];
        }
    }


    const uint64_t sampling_time_us = sampling_time.get_time_us();

    murser_log(DEBUG, "Sampling took " HLOG_FMT_NUMBER("%6.02lf") " [s] over " HLOG_FMT_UINT64 " attempts; sampled "
              HLOG_FMT_UINT " positive transitions.",
              ((double) sampling_time_us) / 1.0e6,
              attempts_total,
              sample_qtt
              );

    return sample_qtt;
}




/**
 *  @brief      Step #2, iterating the temperature until the wanted acceptance probability.
 *  @details    Equation (6) from the T_1 of equation (7), doubling p on oscillation, until \chi(T_n) ~ `chi_wanted`.
 *              Expects valid parameters (@ref validate_parameters_) and `sample_qtt` >= 1.
 *
 *              Also logs the effective sample size (\sum w)^2 / \sum w^2 of the weights w_t = e^{-E_min,t / T}.
 *              At low temperatures they pile onto the lowest-energy samples, and the estimate rests on those few.
 *  @param      chi_wanted  `param.chi_0` (final temperature).
 *  @return     The temperature, or 0 if it ever stops being finite and positive or doesn't converge.
 */
static double iterate_temperature_(const MURSER::PT_WarmUpParameters & param, const double chi_wanted,
                                   const std::vector<positive_transition> & transitions, const uint32_t sample_qtt)
{
    PTAPI::ExecTime iterating_time;

    positive_transition least = transitions[0];
    double delta_sum = 0.0;

    for (uint32_t sample_index = 0u; sample_index < sample_qtt; ++ sample_index) {
        least.min   = std::min(least.min, transitions[sample_index].min);
        least.max   = std::min(least.max, transitions[sample_index].max);

        delta_sum   += transitions[sample_index].max - transitions[sample_index].min;
    }


    const double log_chi_wanted = std::log(chi_wanted);

    // Equation (7).
    double t_n      = - (delta_sum / (double) sample_qtt) / log_chi_wanted;
    double t_prev   = t_n;
    double p        = 1.0;
    double log_chi  = log_chi_(transitions, sample_qtt, least, t_n);

    uint64_t iteration = 0u;
    for (; iteration < param.iterations_max; ++ iteration) {

        const double variation = std::fabs(std::exp(log_chi) - chi_wanted);

        if (variation <= param.epsilon) {
            // ok: eps halt.
            break;
        }


        // eq. 6.
        // both logarithms are negative, so the temperature stays positive.
        const double t_next = t_n * std::pow( log_chi / log_chi_wanted, 1.0 / p );

        // under- or overflow leaves no meaningful temperature to go on with.
        if ((! std::isfinite(t_next)) || (t_next <= 0.0)) {
            murser_log(ERROR, "Temperature broke down at iteration " HLOG_FMT_UINT64 ": T = " HLOG_FMT_DOUBLE ".", iteration, t_next);
            return 0.0;
        }

        // Oscillation: doubles p (end of section 1.1).
        if (((t_next - t_n) * (t_n - t_prev)) < 0.0) {
            p *= 2.0;
        }

        t_prev  = t_n;
        t_n     = t_next;
        log_chi = log_chi_(transitions, sample_qtt, least, t_n);
    }


    if (iteration >= param.iterations_max) {
        // T_n doesn't meet the wanted acceptance probability, so it isn't the temperature asked for.
        murser_log(ERROR, "Didn't converge: chi(T) = " HLOG_FMT_DOUBLE ", wanted " HLOG_FMT_DOUBLE ".",
                   std::exp(log_chi), chi_wanted);
        return 0.0;
    }


    // effective sample size, shifted by the least energy as in @ref log_chi_ so that the weights don't underflow.
    double weight_sum           = 0.0;
    double weight_squared_sum   = 0.0;

    for (uint32_t sample_index = 0u; sample_index < sample_qtt; ++ sample_index) {
        const double weight = std::exp(- (transitions[sample_index].min - least.min) / t_n);
        weight_sum          += weight;
        weight_squared_sum  += weight * weight;
    }

    // weight_squared_sum >= 1, since there's an e^0 term.
    const double effective_sample_size = (weight_sum * weight_sum) / weight_squared_sum;


    const uint64_t elapsed = iterating_time.get_time_us();
    murser_log(DEBUG, "Temperature iteration took " HLOG_FMT_UINT64 " [us]. T = " HLOG_FMT_DOUBLE " (Chi = " HLOG_FMT_DOUBLE ", p = " HLOG_FMT_DOUBLE ", "
              HLOG_FMT_UINT64 " iteration(s)); effective sample size: " HLOG_FMT_DOUBLE " of " HLOG_FMT_UINT ".",
              elapsed, t_n, std::exp(log_chi), p, iteration, effective_sample_size, sample_qtt);
    return t_n;
}


/**
 *  @brief      Checks every parameter, logging each troublesome one (not only the first).
 *  @return     If all of them are usable.
 */
static inline bool
validate_parameters_(const MURSER::PT_WarmUpParameters & param)
{
    // tracks the validity...
    bool valid = true;

    if (param.sample_count == 0u) {
        murser_log(WARNING, "Nothing to sample (sample count is " HLOG_FMT_UINT ").", 0u);
        valid = false;
    }

    if (param.attempts_per_sample == 0u) {
        murser_log(WARNING, "Nothing would be attempted (attempts per sample is " HLOG_FMT_UINT ").", 0u);
        valid = false;
    }

    // strictly in ]0, 1[, since ln(0) is undefined and ln(1) = 0 divides equations (6) and (7). The negation catches NaN too.
    if (! ((param.chi_0 > 0.0) && (param.chi_0 < 1.0))) {
        murser_log(ERROR, "Must hold 0 < Chi0 < 1; got Chi0 = " HLOG_FMT_DOUBLE ".", param.chi_0);
        valid = false;
    }

    // positive, finite and narrower than the distances from chi_0 to 0 and to 1, else any temperature would do.
    else {
        const double epsilon_bound = std::min(param.chi_0, 1.0 - param.chi_0);

        if (! (std::isfinite(param.epsilon) && (param.epsilon > 0.0) && (param.epsilon < epsilon_bound))) {
            murser_log(ERROR, "Epsilon must lie in ]0, min(Chi0, 1 - Chi0)[ = ]0, " HLOG_FMT_DOUBLE "[; got "
                       HLOG_FMT_DOUBLE ".", epsilon_bound, param.epsilon);
            valid = false;
        }
    }

    // the stopping criterion is only ever checked inside the iteration.
    if (param.iterations_max == 0u) {
        murser_log(ERROR, "No iteration allowed (iterations max is " HLOG_FMT_UINT ").", 0u);
        valid = false;
    }

    return valid;
}


MURSER::PT_WarmUpResult MURSER::
warm_up(
    MURSER::Problem & problem,
    const MURSER::PT_WarmUpParameters param,
    const MURSER::ExecutionContext & execution_context)
{   /*  Computes the PT's final (hottest) temperature, as in Ben-Ameur (2004), "Computing the
     *  Initial Temperature of Simulated Annealing".
     *
     *  To that, samples random positive transitions (a random state and a neighbor of it), then iterates eq. 6
     *  from the T_1 of eq. 7, doubling p on oscillation, until \chi(T_n) ~ \chi_0.
     *
     *  The neighbor is generated as PT does (the replica's @ref NHS_Set).
     */

    if (! validate_parameters_(param)) {
        murser_log(ERROR, "Invalid parameters.");
        return MURSER::PT_WarmUpResult{ };
    }


    // we want as many threads as are there to sped up the sampling process...
    const uint32_t thread_qtt = execution_context.thread_qtt;

    murser_log(INFO, "Warming up. Chi0: " HLOG_FMT_NUMBER("%06.2lf")
        "%%, parallelization degree: " HLOG_FMT_UINT " thread(s).",
        100.0 * param.chi_0,
        thread_qtt);


    //  Step #1: sampling the positive transitions.
    std::vector<positive_transition> transitions(param.sample_count);
    const uint32_t sample_qtt = sample_positive_transitions_(problem, param, thread_qtt, transitions);

    if (sample_qtt == 0u) {
        murser_log(ERROR, "No positive transition sampled.");
        return MURSER::PT_WarmUpResult{ };
    }


    //  Step #2: iterating the temperature until the wanted acceptance probability.
    const double tempr_max = iterate_temperature_(param, param.chi_0, transitions, sample_qtt);

    // 0 is step #2's failure.
    const bool success = tempr_max > 0.0;

    murser_log(DEBUG, "Final temperature: " HLOG_FMT_DOUBLE ".", tempr_max);
    return MURSER::PT_WarmUpResult{
        .success   = success,
        .tempr_max = tempr_max,
    };
}
