/**
 *  @file       <PTAPI/Problem.hpp>
 *  @brief      Defines the @ref Solution and the @ref Problem.
 *  @details    ...
 *
 *  @copyright
 *  Copyright (c) @JavaCaeLa
 *
 *  This file is licensed under the Creative Commons
 *  Attribution-NonCommercial (CC BY-NC) license.
 *
 *  @author @JavaCaeLa
 *  @see    https://github.com/JavaCaeLa
 *
 *
 *  -------------------------
 *  @section    Modifications
 *
 *  This src. file has been modified from the original version, at https://github.com/ALBA-CODES/PTAPI.
 *  Changes include:
 *      - Addition of namespaces;
 *      - Minor re-structuring;
 *      - Minor documentation;
 *      - Replica-aware `construction`/`neighbor` (`replica_id` parameter);
 *      - Acceptance draws via `Problem::uniform(replica_id)`;
 *      - Only valid solutions kept as the best (`Solution::is_valid`).
 *
 *  @date   August 2026.
 *  @author @HexagonalUniverse
 */

#pragma once

#include <math.h> // for the `INFINITY` float-precision number constant.
#include <vector>
#include <climits>
#include <cstdint>
#include <random>


namespace PTAPI {

/**
 *
 */
struct Solution
{
    /**
     *  Cached solution evaluation value.
     */
    double evalSol = INFINITY;

    /**
     *  Internal flags
     *  (not documented :D)
     */
    bool Nup, Ndown;

    /**
     *  Only valid solutions are kept as the best.
     *  Default: all valid.
     */
    virtual bool is_valid(void) const { return true; }

    virtual ~Solution(void) = default;
};


/**
 *
 * @tparam S
 */
template<typename S>
class Problem {
	private:
		PTAPI::Solution bestSol;


	public:
		Problem(void) = default;
		virtual ~Problem(void) = default;

		void setBestSol(const S & sol);
		/** `replica_id` in [0, R), in temperature order (0 = first temperature of the distribution). */
		virtual S construction(uint32_t replica_id) = 0;
		virtual S neighbor(const S & sol, uint32_t replica_id) = 0;
		virtual double evaluate(const S & sol) = 0;

		/** Uniform real in [0, 1) for replica `replica_id`'s acceptance tests (Metropolis and swap). */
		virtual double uniform(uint32_t replica_id)
		{
			(void) replica_id;

		    // esse foi o jeito que achei que ter esse callback de geração aleatória sem comprometer o comportamento antigo...
			thread_local std::default_random_engine gen;
			return std::uniform_real_distribution<double>{}(gen);
		}

		/** Called when replica `replica_id` rejects `rejected_solution` (Metropolis). Default: nothing. */
		virtual void inform_rejected(uint32_t replica_id, const S & rejected_solution) { (void) replica_id; (void) rejected_solution; }

		/** Called with replica `replica_id`'s current temperature: before its construction and at each MCL batch start. Default: nothing. */
		virtual void inform_temperature(uint32_t replica_id, double temperature) { (void) replica_id; (void) temperature; }
};

template<typename S>
void PTAPI::Problem<S>::setBestSol(const S & sol) {
    // blank
}

}
