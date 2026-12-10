/** @file       <hsched.h>
 *  @brief      Public interface of the solver library.
 *  @details    HSCHED application interface.
                idea descontinuada de criar uma biblioteca geral pra scheduling...
 *  @date       August 2026.
 *  @author     @HexagonalUniverse
 **/

#if ! defined(__PUBLIC_HSCHED_HEADER_FILE__)
#define __PUBLIC_HSCHED_HEADER_FILE__


#include <inttypes.h>


/*
 *
 *	Annotations
 *
 */

#if defined(__cplusplus)
#define HSCHED_API          extern "C"
#else
#define HSCHED_API
#endif

#define HSCHED_INTERNAL
#define HSCHED_ASYNC



/*
 *
 *	Module
 *
 */

/**
 *	Initializes the HSCHED module.
 */
HSCHED_API int hsched_init(void);


/**
 *	Runs the event-loop.
 */
HSCHED_API int hsched_run(void);


/**
 *
 */
HSCHED_API int hsched_exit(void);


/** MURSER solver's version. @ref solve_MURSER logs it, so the running build can be told apart. */
#define MURSER_SOLVER_VERSION_MAJOR     0
#define MURSER_SOLVER_VERSION_MINOR     1
#define MURSER_SOLVER_VERSION_PATCH     0

/**
 *  @brief      MURSER solver driver.
 */
HSCHED_API int solve_MURSER(int argc, const char * argsv[]);


#endif // ! defined(__PUBLIC_HSCHED_HEADER_FILE__)
