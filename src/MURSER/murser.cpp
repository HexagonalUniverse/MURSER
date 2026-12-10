/** @file       <MURSER/murser.cpp>
 *  @brief		Reads an instance in li2025's format.
 *  @date       August 2026.
 *  @author     @HexagonalUniverse
 **/

// C > C++
#include <math.h>

// serialization...
#include <stdio.h>
#include <string.h>

// randomness
#include <random>

#define HLOG_MODULE_COLOR	{ 40, 70, 150 }
#define HLOG_MODULE_NAME    "MURSER"
#include "murser.hpp"
using namespace MURSER;


static constexpr bool log_ = true;



/*
 *
 *  Serialization
 *
 */

template<typename T>
static int _parse_line_array(FILE * const file, uint32_t read_qtt, T * const array, const char * fmt_string) {
    int read = 0;
    int scan_rc = 0;

    for (uint32_t index = 0u; index < read_qtt; ++ index) {
         scan_rc = fscanf(file, fmt_string, array + index);
        if (scan_rc != 1) {
            murser_log(WARNING, "DEU NÃO, EM " HLOG_FMT_UINT ", RC: " HLOG_FMT_RC, index, scan_rc);
            return - 1;
        }

        ++ read;
        scan_rc = fscanf(file, " ");
        if (scan_rc != 0) {
            murser_log(WARNING, "CADE MEU ESPAÇO");
            return - 1;
        }
    }

    scan_rc = fscanf(file, "\n");
    if (scan_rc != 0) {
        murser_log(WARNING, "CADE MEU BARRA n");
        return - 2;
    }

    return read;
}


static int _parse_instance_file_from_li2025(const char * filename, MURSER_Instance & instance)
{
    FILE * const instance_file = fopen(filename, "r");
    if (instance_file == NULL) {
        murser_log(ERROR, "Couldn't open " HLOG_FMT_STRING ".", filename);
        return 1;
    }

    int32_t parse_rc        = 0;

    // Tracks the line in the file.
    // To that, assumes that each of the macros of the framework below correspond to a line.
    uint32_t parsing_line   = 1u;

#define PARSE(_ExpectedFieldCount, _FmtString, ...)                                             \
    if (fscanf(instance_file, _FmtString __VA_OPT__(,) __VA_ARGS__) != _ExpectedFieldCount) {   \
        murser_log(WARNING, "Failed to parse " HLOG_FMT_STRING ".", _FmtString);                       \
        goto ERROR_CLEANUP;                                                                     \
    }                                                                                           \
    ++ parsing_line;

#define PARSE_UINT_ARRAY(_Qtt, _Array)                                                                              \
    parse_rc = _parse_line_array<uint32_t>(instance_file, _Qtt, _Array, "%u");                                      \
    if ((parse_rc <= 0) || ((uint32_t) parse_rc != _Qtt))  {                                                        \
        murser_log(WARNING, "Couldn't parse uint array.");                                                                 \
        goto ERROR_CLEANUP;                                                                                         \
    }                                                                                                               \
    ++ parsing_line;

    // First lines: "budget" followed its value.
    uint32_t budget;
    PARSE(0, "budget\n")
    PARSE(1, "%u\n", &budget)
    instance.resc_budget = (Resource) budget;

    // Machine's basal consumption-rate.
    PARSE(0, "per_unit_time_cost_of_each_machine\n")
    PARSE_UINT_ARRAY(instance.machine_qtt, instance.resc_rates.data())

    //
    PARSE(0, "job_processing_time_on_each_machine\n")
    for (uint32_t job_id = 0u; job_id < instance.job_qtt; ++ job_id) {
        PARSE_UINT_ARRAY(instance.machine_qtt, instance.processing_times.at(job_id).data())
    }

    //
    PARSE(0, "per_unit_time_realse_of_each_job\n") // Yes, there's a typo in the data...
    for (uint32_t job_id = 0u; job_id < instance.job_qtt; ++ job_id) {
        PARSE(1, "%u\n", &instance.release_times[job_id])
    }

    //
    PARSE(0, "per_unit_setup_time__of_each_machine\n")
    for (uint32_t machine_id = 0u; machine_id < instance.machine_qtt; ++ machine_id) {
        //murser_log(TRACE, "MACHINE " HLOG_FMT_UID, (size_t) machine_id);

        for (uint32_t job_id = 0u; job_id < instance.job_qtt; ++ job_id) {
            //murser_log(TRACE, "JOB " HLOG_FMT_UID, (size_t) job_id);
            PARSE_UINT_ARRAY(instance.job_qtt, instance.setup_times.at(machine_id).at(job_id).data())
        }

        PARSE(0, "\n");
    }

#undef PARSE
#undef PARSE_UINT_ARRAY

    fclose(instance_file);
    return 0;

    ERROR_CLEANUP:
    murser_log(WARNING, "DEU RUIM NÉ PAI, FILE LINE: " HLOG_FMT_UID, (size_t) parsing_line);
    fclose(instance_file);
    return 2;
}


static inline void parse_li2025_instance_filename_(void)
{

}


int MURSER::read_instance_from_li2025(const char * filename, MURSER_Instance & instance)
{   // C++ impl., based on parameter reference...

    if (filename == NULL) {
        // invalid parameter...
        return  - 1;
    }

    // zeroing the structure.
    instance = MURSER_Instance{};


    /*
     *  Parsing the instance filename.
     */

    const char * base_path = strrchr(filename, '/');

    if (base_path != NULL) {
        ++ base_path;

    } else {
        base_path = filename;
    }


    // data parameters.
    struct {
        uint32_t machine_qtt;
        uint32_t job_qtt;

        uint32_t processing_time_range_min;
        uint32_t processing_time_range_max;

        uint32_t setup_time_range_min;
        uint32_t setup_time_range_max;

        float resource_scale_control_factor;
        float release_time_factor;

    } param{};

    bool have_job_zero = false;

    // @TODO
    parse_li2025_instance_filename_();

    if (base_path[0] == '0') {
        have_job_zero = true;
        ++ base_path;
        printf("BASE PATH: " HLOG_FMT_STRING ".\n", base_path);
    }


    // M{m}_N{n}_P1_P99_S1_S{Max_st}_alpha{α}_Rf{Rf}_NA.txt
#if defined(_WIN32)
    const int scan_rc = _snscanf(base_path, FILENAME_MAX,

#elif defined(__linux__)
    const int scan_rc = sscanf(base_path,
#endif
        "M%u_N%u_P%u_P%u_S%u_S%u_alpha%f_Rf%f",
            &param.machine_qtt,
            &param.job_qtt,
            &param.processing_time_range_min,
            &param.processing_time_range_max,
            &param.setup_time_range_min,
            &param.setup_time_range_max,
            &param.resource_scale_control_factor,
            &param.release_time_factor
        );

    constexpr int expected_fields = sizeof(param) / sizeof(uint32_t); // @TODO for instance, all fields have 4 [B].

    if (scan_rc < 0) {
        murser_log(ERROR, "Failed on scanning " HLOG_FMT_STRING ": RC = " HLOG_FMT_RC ".", filename, scan_rc);
        return - 2;
    }

    else if (scan_rc != expected_fields) {
        murser_log(ERROR, "Failed on scanning " HLOG_FMT_STRING ": parsed " HLOG_FMT_INT " / " HLOG_FMT_INT ".",
            filename, scan_rc, expected_fields);
        return - 3;
    }


    instance.machine_qtt    = param.machine_qtt;
    instance.job_qtt        = param.job_qtt;
    instance.meta.stsd_max  = param.setup_time_range_max;
    instance.meta.ptime_max = param.processing_time_range_max;


    /*
     *  Pre-allocation
     */

    instance.processing_times.resize(instance.job_qtt);
    for (std::vector<Time> & ptime_machine : instance.processing_times) {
        ptime_machine.resize(instance.machine_qtt);
    }

    instance.setup_times.resize(instance.machine_qtt);
    for (std::vector<std::vector<Time>> & stsd_machine : instance.setup_times) {
        stsd_machine.resize(instance.job_qtt);

        for (std::vector<Time> & stsd_machine_job : stsd_machine) {
            stsd_machine_job.resize(instance.job_qtt);
        }
    }

    instance.resc_rates.resize(instance.machine_qtt);
    instance.release_times.resize(instance.job_qtt);


    /*
     *  Parsing the instance file.
     */

    const int parse_rc = _parse_instance_file_from_li2025(filename, instance);
    if (parse_rc != 0) {
        return - 4;
    }


    /*
     *  Job #0 is no longer expanded. The first job's setup is the diagonal, as in li2025.
     */

    /*
    if (! have_job_zero) {
        murser_log(TRACE, "Expanding instance...");

        instance.job_qtt += 1;

        // Job #0 processing times...
        instance.processing_times.insert(
            instance.processing_times.begin(),
            std::vector<Time>(instance.machine_qtt, Time(0u)));


        // Release...
        instance.release_times.insert(instance.release_times.begin(), Time(0u));


        // Setup...
        for (auto & stsd_machine : instance.setup_times) {

            for (auto & stsd_machine_job : stsd_machine) {
                stsd_machine_job.insert(stsd_machine_job.begin(), Time(0u));
            }

            stsd_machine.insert(stsd_machine.begin(), std::vector<Time>(instance.job_qtt, Time(0u)));
        }


        murser_log(DEBUG, "Instance expanded to include JOB #0");
    }
    */

    if (have_job_zero) {
        // the file's job #0 goes away, and its setups (s_0jk) go onto the diagonal.
        for (auto & stsd_machine : instance.setup_times) {
            for (uint32_t job_id = 1u; job_id < instance.job_qtt; ++ job_id) {
                stsd_machine.at(job_id).at(job_id) = stsd_machine.at(0u).at(job_id);
            }

            stsd_machine.erase(stsd_machine.begin());
            for (auto & stsd_machine_job : stsd_machine) {
                stsd_machine_job.erase(stsd_machine_job.begin());
            }
        }

        instance.processing_times.erase(instance.processing_times.begin());
        instance.release_times.erase(instance.release_times.begin());
        instance.job_qtt -= 1;

        murser_log(DEBUG, "Instance's JOB #0 folded onto the diagonal.");
    }


    instance.meta.filename = std::string(filename);

    // Done.
    return 0;
}
