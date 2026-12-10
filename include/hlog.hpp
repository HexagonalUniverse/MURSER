/** @file       <hlog.hpp>
 *  @brief		Defines the logging system.
 *  @details    C++ version.
 *  @date       September 2026.
 *  @author     @HexagonalUniverse
 **/

#if ! defined(__PUBLIC_HLOG_CPP_HEADER_FILE__)
#define __PUBLIC_HLOG_CPP_HEADER_FILE__


#if ! defined(__cplusplus)
#error "This is a C++ header file"

#endif


#include "hlog.h"


// @TODO exceptions that logs?

#include <stdexcept>


namespace hlog {

struct exception : std::runtime_error {
    explicit exception(const char * c_str) noexcept : runtime_error(c_str)
    {

    }


    virtual ~exception(void) = default;
};
}


#endif // __PUBLIC_HLOG_CPP_HEADER_FILE__