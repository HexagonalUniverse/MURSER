/**
 *  @file       <li2025/li2025.h>
 *  @brief      Boundary between our CLI (<cli.cpp>) and li2025's programs, their code (<external/li2025/*.cpp>).
 *  @details    Each of their programs defines these, its main turned into @ref li2025_main.
 *  @date       November 2026.
 *  @author     @HexagonalUniverse
 **/

#pragma once

#include <stdint.h>


/** Their static limits: `Max_Nmach` and `Max_Njob`. */
extern const int32_t li2025_machine_qtt_max;
extern const int32_t li2025_job_qtt_max;

/** Their runs per instance: `Time`. */
extern const int32_t li2025_run_qtt_default;


/**
 *  @brief      Their main, on one instance: reads it, runs `run_qtt` times from the one seed, prints as they do.
 *  @param      time_limit  Per run [s].
 *  @returns    0.
 */
int li2025_main(const char * const instance_filename, const int32_t machine_qtt, const int32_t job_qtt,
                const uint32_t seed, const int32_t run_qtt, const double time_limit);
