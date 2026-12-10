/** @file       <src/drv/MURSER.cpp>
 *  @details    MURSER execution-output driver.
 *              Reads an execution output (.out), reconstructs the solution internally and saves it.
 *  @date       October 2026.
 *  @author     @HexagonalUniverse
 **/

#define HLOG_MODULE_COLOR	{ 150, 70, 40 }
#define HLOG_MODULE_NAME    "MURSER-drv"
#include <hsched.h>
#include "MURSER/murser.hpp"
#include "MURSER/decoder.hpp"

#include <CLI/CLI11.hpp>

#include <stdio.h>
#include <string.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>


/*
 *
 *  Execution output (.out)
 *
 */

/**
 *  What is read from an execution output.
 *  Mirrors what @ref MURSER::ExecutionStats::write() writes (non-escaped @ref MURSER::Schedule::snprint()).
 */
struct ExecutionOutput {
    std::string instance_filename;

    /*  Declared values, so the reconstruction can be checked against. */
    MURSER::Time        makespan                = 0u;
    MURSER::Resource    resource_consumption    = 0u;

    struct Machine {
        MURSER::MachineID           machine_id;
        MURSER::Time                completion_time;
        MURSER::Resource            resource_consumption;
        std::vector<MURSER::JobID>  sequence;
    };

    std::vector<Machine> machines;
};


/**
 *  Parses a single machine line, as in:
 *      "[->]\tM01 (C = 095, U = 0312, # = 008 jobs) < 145 022 ... >"
 *      "\tM04 (C = 000, U = 00000, # = 000 jobs) (Empty)"
 *  @returns    If the line is a machine line.
 */
static bool
parse_machine_line_(const char * line, ExecutionOutput::Machine & machine)
{
    if (strncmp(line, "->", 2) == 0) {
        line += 2;
    }

    uint32_t machine_number = 0u, completion_time = 0u, resource = 0u, job_count = 0u;
    int consumed = 0;

    if (sscanf(line, " M%u (C = %u, U = %u, # = %u jobs) %n",
            &machine_number, &completion_time, &resource, &job_count, &consumed) != 4) {
        return false;
    }

    if (machine_number == 0u) {
        throw std::runtime_error("Machine numbering is 1-based.");
    }

    machine.machine_id              = machine_number - 1u;
    machine.completion_time         = completion_time;
    machine.resource_consumption    = resource;
    machine.sequence.clear();

    line += consumed;
    if (strncmp(line, "(Empty)", 7) == 0) {
        // no jobs.
    }
    else if (line[0] == '<') {
        ++ line;

        uint32_t job_id = 0u;
        while (sscanf(line, " %u%n", &job_id, &consumed) == 1) {
            machine.sequence.push_back(job_id);
            line += consumed;
        }

        consumed = 0;
        if (sscanf(line, " >%n", &consumed) != 0 || consumed == 0) {
            throw std::runtime_error("Unterminated job sequence on machine M" + std::to_string(machine_number) + ".");
        }
    }
    else {
        throw std::runtime_error("Unexpected sequence on machine M" + std::to_string(machine_number) + ".");
    }

    if (machine.sequence.size() != job_count) {
        throw std::runtime_error("Declared job count mismatch on machine M" + std::to_string(machine_number) + ".");
    }

    return true;
}


static ExecutionOutput
read_execution_output_(const std::string & filename)
{
    std::ifstream file(filename);
    if (! file) {
        throw std::runtime_error("Couldn't open \"" + filename + "\".");
    }

    ExecutionOutput output;
    bool read_header = false;

    std::string line;
    while (std::getline(file, line)) {
        if (! line.empty() && line.back() == '\r') {
            line.pop_back();
        }


        // instance-filename: "<path>"; old outputs: Instance: "<path>"
        const bool new_instance_line = line.rfind("instance-filename: \"", 0) == 0;
        if (new_instance_line || (line.rfind("Instance: \"", 0) == 0)) {
            const size_t begin  = new_instance_line ? strlen("instance-filename: \"") : strlen("Instance: \"");
            const size_t end    = line.rfind('"');

            if (end == std::string::npos || end < begin) {
                throw std::runtime_error("Malformed instance line.");
            }

            output.instance_filename = line.substr(begin, end - begin);
            continue;
        }


        // Schedule ID:#9 cost: 121 [T], waste: 7515 [R] (eval: 121.560277). Sequences:
        // old outputs: "Schedule #ID:#9 ...".
        if (line.rfind("Schedule ", 0) == 0) {
            const char * const cost = strstr(line.c_str(), "cost:");
            if (cost == NULL || sscanf(cost, "cost: %u [T], waste: %u [R]",
                    &output.makespan, &output.resource_consumption) != 2) {
                throw std::runtime_error("Malformed schedule header.");
            }

            read_header = true;
            continue;
        }


        if (read_header) {
            ExecutionOutput::Machine machine;

            if (parse_machine_line_(line.c_str(), machine)) {
                if (machine.machine_id != output.machines.size()) {
                    throw std::runtime_error("Machines out of order.");
                }

                output.machines.push_back(std::move(machine));
            }
        }
    }


    if (output.instance_filename.empty()) {
        throw std::runtime_error("No instance specified in the output.");
    }
    else if (! read_header) {
        throw std::runtime_error("No solution in the output.");
    }

    return output;
}





/*
 *
 *  Reconstruction
 *
 */

/**
 *  Builds the schedule from the read sequences.
 *  @returns    How many discrepancies there were w.r.t. the declared values.
 */
static uint32_t
build_schedule_(const ExecutionOutput & output, const MURSER::Instance & instance, MURSER::Schedule & schedule)
{
    if (output.machines.size() != instance.machine_qtt) {
        throw std::runtime_error("Machine count mismatch: output has " + std::to_string(output.machines.size()) +
            ", instance has " + std::to_string(instance.machine_qtt) + ".");
    }

    const MURSER::ScheduleDecoder decoder(instance);
    decoder.init(schedule);

    // Each job is scheduled exactly once.
    std::vector<bool> scheduled(instance.job_qtt, false);

    for (const ExecutionOutput::Machine & machine : output.machines) {
        // the output's numbering is 1-based.
        for (const uint32_t job_number : machine.sequence) {

            if (job_number == 0u || job_number > instance.job_qtt) {
                throw std::runtime_error("Invalid job J" + std::to_string(job_number) + ".");
            }

            const MURSER::JobID job_id = job_number - 1u;

            if (scheduled[job_id]) {
                throw std::runtime_error("Job J" + std::to_string(job_number) + " scheduled more than once.");
            }

            scheduled[job_id] = true;
            decoder.insert(schedule, machine.machine_id, job_id);
        }
    }

    uint32_t discrepancies = 0u;

    for (MURSER::JobID job_id = 0u; job_id < instance.job_qtt; ++ job_id) {
        if (! scheduled[job_id]) {
            hlog_warning("Job J" HLOG_FMT_UINT " isn't scheduled.", job_id + 1u);
            ++ discrepancies;
        }
    }


    if (! schedule.feasible) {
        hlog_warning("Reconstructed schedule is invalid (resource budget exceeded).");
    }


    /*  Checking against the declared values. */

    for (const ExecutionOutput::Machine & machine : output.machines) {
        const MURSER::MachineProperties & properties = schedule.machines.at(machine.machine_id);

        if (properties.completion_time != machine.completion_time ||
            properties.resource_consumption != machine.resource_consumption)
        {
            hlog_warning("M" HLOG_FMT_UINT ": declared (C = " HLOG_FMT_UINT ", U = " HLOG_FMT_UINT "), "
                "computed (C = " HLOG_FMT_UINT ", U = " HLOG_FMT_UINT ").",
                machine.machine_id + 1u,
                machine.completion_time, machine.resource_consumption,
                properties.completion_time, properties.resource_consumption);
            ++ discrepancies;
        }
    }

    if (schedule.makespan != output.makespan || schedule.resource_consumption != output.resource_consumption) {
        hlog_warning("Declared (cost = " HLOG_FMT_UINT ", waste = " HLOG_FMT_UINT "), "
            "computed (cost = " HLOG_FMT_UINT ", waste = " HLOG_FMT_UINT ").",
            output.makespan, output.resource_consumption,
            schedule.makespan, schedule.resource_consumption);
        ++ discrepancies;
    }

    return discrepancies;
}





/*
 *
 *  Driver
 *
 */

static int
run_(int argc, const char ** argsv)
{
    std::string out_filename;
    std::string instance_filename;

    std::string svg_filename;
    std::string tikz_filename;

    bool show_solution  = false;
    bool escape         = false;
    bool strict         = false;


    CLI::App app("MURSER: reconstructs a solution from an execution output (.out) and saves it.");

    app.add_option("out", out_filename, "Execution output (.out)")
        ->required()
        ->check(CLI::ExistingFile);

    app.add_option("-i,--instance", instance_filename, "Instance file (overrides the one on the output)")
        ->check(CLI::ExistingFile);

    app.add_option("--save-svg", svg_filename, "Saves the Gantt SVG to the given file")
        ->expected(0, 1);

    app.add_option("--save-tikz", tikz_filename, "Saves the Gantt TikZ (LaTeX) to the given file")
        ->expected(0, 1);

    app.add_flag("-s,--show", show_solution, "Prints the reconstructed solution");
    app.add_flag("--escape", escape, "Prints with ANSI escape codes");
    app.add_flag("--strict", strict, "Fails if the reconstruction disagrees with the output");

    try {
        app.parse(argc, argsv);

    } catch (const CLI::ParseError & e) {
        return app.exit(e);
    }


    // `--save-*` without a filename: next to the .out.
    const auto default_path_ = [&out_filename](const char * extension) {
        return std::filesystem::path(out_filename).replace_extension(extension).string();
    };

    if (app.count("--save-svg") && svg_filename.empty()) {
        svg_filename = default_path_(".svg");
    }

    if (app.count("--save-tikz") && tikz_filename.empty()) {
        tikz_filename = default_path_(".tex");
    }


    /*  out -> solution. */

    try {
        const ExecutionOutput output = read_execution_output_(out_filename);

        if (instance_filename.empty()) {
            instance_filename = output.instance_filename;
        }


        MURSER::Instance instance;
        if (MURSER::read_instance_from_li2025(instance_filename.c_str(), instance) != 0) {
            hlog_fatal("Couldn't read instance " HLOG_FMT_STRING ".", instance_filename.c_str());
            return - 2;
        }


        MURSER::Schedule schedule;
        const uint32_t discrepancies = build_schedule_(output, instance, schedule);

        if (discrepancies != 0u) {
            hlog_warning(HLOG_FMT_UINT " discrepancies with the output.", discrepancies);

            if (strict) {
                return - 3;
            }
        }


        /*  Reporting. */

        fprintf(stderr, "Makespan: %u [T]\n", (uint32_t) schedule.makespan);
        fprintf(stderr, "Waste: %u [U]\n", (uint32_t) schedule.resource_consumption);
        fprintf(stderr, "Valid: %s\n", schedule.is_valid() ? "yes" : "no");

        if (show_solution) {
            static char solution_buffer[1024 * 1024] = { 0 };
            schedule.snprint(instance, solution_buffer, sizeof(solution_buffer), false, escape);
            fprintf(stderr, "%s\n", solution_buffer);
        }


        /*  solution -> save. */

        int rc = 0;

        if (! svg_filename.empty()) {
            if (schedule.write_gantt_svg(instance, svg_filename.c_str()) != 0) {
                rc = - 4;

            } else {
                fprintf(stderr, "Saved \"%s\".\n", svg_filename.c_str());
            }
        }

        if (! tikz_filename.empty()) {
            if (schedule.write_gantt_tikz(instance, tikz_filename.c_str()) != 0) {
                rc = - 4;

            } else {
                fprintf(stderr, "Saved \"%s\".\n", tikz_filename.c_str());
            }
        }

        return rc;

    } catch (const std::exception & e) {
        hlog_fatal("" HLOG_FMT_STRING, e.what());
        return - 1;
    }
}


int main(int argc, const char ** argsv)
{
    if (hsched_init() != 0) {
        return - 1;
    }

    const int rc = run_(argc, argsv);

    hsched_exit();
    return rc;
}
