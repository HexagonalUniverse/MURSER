/**
 *  @file       <MURSER/solve/execution-context.cpp>
 *  @brief		Execution context, what the solver queries from the system once.
 *  @date       October 2026.
 *  @author     @HexagonalUniverse
 **/

#include "solver.hpp"
using namespace MURSER;


#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <thread>

#if defined(_WIN32)
#include <direct.h>
#else
#include <sys/utsname.h>
#include <unistd.h>
#endif


/**
 *  Fills `buffer` with the current local time, as "YYYY-MM-DD hh:mm:ss +zzzz"; "unknown" when it can't tell.
 */
static void timestamp_string_(char * const buffer, const size_t size)
{
    const time_t now = time(NULL);
    const struct tm * const local = localtime(& now);

    if ((local == NULL) || (strftime(buffer, size, "%Y-%m-%d %H:%M:%S %z", local) == 0u)) {
        snprintf(buffer, size, "unknown");
    }
}


/**
 *  Fills `buffer` with the host's name and system, or "unknown" when it can't tell.
 */
static void host_string_(char * const buffer, const size_t size)
{
#if defined(_WIN32)
    const char * const name = getenv("COMPUTERNAME");
    snprintf(buffer, size, "%s (Windows)", (name == NULL) ? "unknown" : name);
#else
    struct utsname system;
    if (uname(& system) != 0) {
        snprintf(buffer, size, "unknown");
        return;
    }

    // truncation is fine here, and checking the result also silences -Wformat-truncation.
    const int result = snprintf(buffer, size, "%s (%s %s, %s)", system.nodename, system.sysname, system.release, system.machine);
    if (result < 0) {
        snprintf(buffer, size, "unknown");
    }
#endif
}


/**
 *  Fills `buffer` with the working directory, or "unknown" when it can't tell (too long, for instance).
 */
static void working_directory_string_(char * const buffer, const size_t size)
{
#if defined(_WIN32)
    const char * const result = _getcwd(buffer, (int) size);
#else
    const char * const result = getcwd(buffer, size);
#endif

    if (result == NULL) {
        snprintf(buffer, size, "unknown");
    }
}


ExecutionContext MURSER::query_execution_context(const char * const program, const uint32_t thread_count)
{
    ExecutionContext context;

    // hardware_concurrency() may be 0 when it can't tell.
    context.hardware_thread_qtt = std::max(1u, std::thread::hardware_concurrency());
    context.thread_qtt          = (thread_count > 0u) ? thread_count : context.hardware_thread_qtt;

    timestamp_string_(context.timestamp, sizeof(context.timestamp));
    host_string_(context.host, sizeof(context.host));
    working_directory_string_(context.working_directory, sizeof(context.working_directory));
    snprintf(context.program, sizeof(context.program), "%s", (program == NULL) ? "unknown" : program);

    return context;
}
