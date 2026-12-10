/**
 *  @file       <MURSER/nhs/operators.cpp>
 *  @brief      The neighborhood structures in use. This is the only place that names them.
 *  @date       October 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 40, 130, 120 }
#define HLOG_MODULE_NAME    "NHS"
#include "../murser-problem.hpp"
using namespace MURSER;


std::vector<std::unique_ptr<NeighborhoodStructure>> MURSER::nhs_build_mvops(MURSER::RNG & rng, const MURSER::ScheduleDecoder & decoder, const uint32_t mask)
{
    std::vector<std::unique_ptr<NeighborhoodStructure>> structures;

    // the five operators, bit i for the i-th. NHS_Weights refuses an empty set.
    if (mask & (1u << 0u)) { structures.push_back(std::make_unique<MURSER::RandomTransfer>(rng, decoder)); }
    if (mask & (1u << 1u)) { structures.push_back(std::make_unique<MURSER::RandomSwap>(rng, decoder)); }
    if (mask & (1u << 2u)) { structures.push_back(std::make_unique<MURSER::RCT_Swap>(rng, decoder)); }
    if (mask & (1u << 3u)) { structures.push_back(std::make_unique<MURSER::RCT_Transfer>(rng, decoder)); }
    if (mask & (1u << 4u)) { structures.push_back(std::make_unique<MURSER::BM_RandomTransfer>(rng, decoder)); }

    return structures;
}
