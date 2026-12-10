/**
 *  @file       <MURSER/schedule.cpp>
 *  @brief		The schedule's constructor and its global solution ID.
 *  @date       August 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 40, 150, 100 }
#define HLOG_MODULE_NAME    "Schedule"

#include "murser.hpp"
using namespace MURSER;



/*
 *
 *  Schedule
 *
 */

std::atomic<uint64_t> MURSER::Schedule::_global_solution_id { 0u };


MURSER_Schedule::MURSER_Schedule(void) noexcept
{
    // ID.
    solution_id = ++ _global_solution_id;

    PTAPI::Solution::evalSol = (double) makespan;

    // don't know what this is.
    // description on the API nowhere to be found.
    PTAPI::Solution::Nup    = false;
    PTAPI::Solution::Ndown  = false;
}
