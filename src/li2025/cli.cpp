/**
 *  @file       <li2025/cli.cpp>
 *  @brief      CLI for li2025's programs; built once per program, `LI2025_PROGRAM` naming it.
 *  @date       November 2026.
 *  @author     @HexagonalUniverse
 **/

#include "li2025.h"

#include <CLI/CLI11.hpp>

#include <filesystem>
#include <stdio.h>
#include <string>
#include <time.h>


#if ! defined(LI2025_PROGRAM)
#error "LI2025_PROGRAM: the program's name, set by the build."
#endif


/**
 *  @brief      The instance's sizes, from its file name (M{m}_N{n}_...): li2025's files carry none.
 *  @returns    0 on success; negative otherwise.
 */
static int32_t
parse_sizes_(const std::string & filename, int32_t * const machine_qtt, int32_t * const job_qtt)
{
    const std::string base = std::filesystem::path(filename).filename().string();

    if (sscanf(base.c_str(), "M%d_N%d_", machine_qtt, job_qtt) != 2) {
        return - 1;
    }

    return 0;
}


/**
 *  @brief      How many tokens the file has; their readers take them blindly.
 *  @returns    negative if it can't be opened.
 */
static int64_t
count_tokens_(const char * const filename)
{
    FILE * const file = fopen(filename, "r");
    if (file == NULL) {
        return - 1;
    }

    char token[64] = { 0 };
    int64_t count  = 0;

    while (fscanf(file, "%63s", token) == 1) {
        ++ count;
    }

    fclose(file);
    return count;
}


static int32_t
run_(int argc, const char ** argsv)
{
    std::string instance_filename;

    uint32_t seed       = (uint32_t) time(NULL);
    int32_t run_qtt     = li2025_run_qtt_default;
    double time_limit   = 0.0;


    CLI::App app("li2025's " LI2025_PROGRAM " on an instance.");

    app.add_option("instance", instance_filename, "Instance file, in li2025's format and naming")
        ->required()
        ->check(CLI::ExistingFile);

    app.add_option("-s,--seed", seed, "Random seed; the current time by default");

    app.add_option("-r,--runs", run_qtt, "Runs on the instance, all from the one seed")
        ->check(CLI::Range(1, INT32_MAX));

    // their code applies the formula on the small instances as well; the paper, 1 [s].
    app.add_option("-t,--time", time_limit, "Time limit per run [s]; li2025's 10 m n / 1000 by default")
        ->check(CLI::PositiveNumber);

    try {
        app.parse(argc, argsv);

    } catch (const CLI::ParseError & e) {
        return app.exit(e);
    }


    /*  The instance's sizes. */

    int32_t machine_qtt = 0;
    int32_t job_qtt     = 0;

    if (parse_sizes_(instance_filename, &machine_qtt, &job_qtt) != 0) {
        fprintf(stderr, "Couldn't get m, n from the file name \"%s\".\n", instance_filename.c_str());
        return - 2;
    }

    if ((machine_qtt < 1) || (machine_qtt > li2025_machine_qtt_max) || (job_qtt < 1) || (job_qtt > li2025_job_qtt_max)) {
        fprintf(stderr, "Sizes out of li2025's range: m = %d (max %d), n = %d (max %d).\n",
            machine_qtt, li2025_machine_qtt_max, job_qtt, li2025_job_qtt_max);
        return - 3;
    }

    // 5 labels, the budget, m rates, n m processing times, n releases, m n n setups.
    const int64_t m = machine_qtt;
    const int64_t n = job_qtt;
    const int64_t expected_tokens = 5 + 1 + m + n * m + n + m * n * n;
    const int64_t tokens = count_tokens_(instance_filename.c_str());

    if (tokens != expected_tokens) {
        fprintf(stderr, "\"%s\" doesn't match m = %d, n = %d: %lld values, %lld expected.\n",
            instance_filename.c_str(), machine_qtt, job_qtt, (long long) tokens, (long long) expected_tokens);
        return - 4;
    }

    if (app.count("--time") == 0u) {
        time_limit = (10.0 * (double) machine_qtt * (double) job_qtt) / 1000.0;
    }


    /*  Running. */

    fprintf(stderr, LI2025_PROGRAM ": m = %d, n = %d, seed = %u, runs = %d, time limit = %g [s].\n",
        machine_qtt, job_qtt, seed, run_qtt, time_limit);

    return (int32_t) li2025_main(instance_filename.c_str(), machine_qtt, job_qtt, seed, run_qtt, time_limit);
}


int main(int argc, const char ** argsv)
{
    return (int) run_(argc, argsv);
}
