#   <src/MURSER/CMakeLists.txt>
#   ---------------------------
#
#   Builds the solver's library (static), linked into the drivers.


# wildcard: the solver (C++) and its logging (C).
file(GLOB_RECURSE HSCHED_CORE_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/*.c"
)


# library.
add_library(hsched STATIC ${HSCHED_CORE_SOURCES})


target_include_directories(hsched SYSTEM PRIVATE
        "${PROJECT_SOURCE_DIR}/external/PTAPI/include"  # PTAPI
        "${PROJECT_SOURCE_DIR}/external/CLI11/"         # CLI11
)

find_package(Threads REQUIRED)

target_link_libraries(hsched PRIVATE
        project_include
        Threads::Threads
)


set_target_properties(hsched PROPERTIES
        PREFIX ""
        IMPORT_PREFIX ""
        OUTPUT_NAME "hsched"
        RUNTIME_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/bin/cmake-exe
        LIBRARY_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/bin/cmake-exe
)


# each language its own warnings.
target_compile_options(hsched PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:${CXX_WARNINGS}>
        $<$<COMPILE_LANGUAGE:C>:${CC_WARNINGS}>
        ${CC_OPTIMIZATION}
)



#
#   Options
#

option(HSCHED_ENABLE_HLOG "Enable HLOG in the HSCHED module" ON)
option(HSCHED_VERBOSE_HLOG "Enable HLOG trace messages" OFF)

# needs SDL3's headers, which this repository doesn't carry.
option(HSCHED_MURSER_DEBUG_RUN "Enable debug of the runs" OFF)



if      (NOT HSCHED_ENABLE_HLOG)
    target_compile_definitions(hsched PRIVATE HLOG_DEACTIVATE)
endif   ()

if      (HSCHED_VERBOSE_HLOG)
    target_compile_definitions(hsched PRIVATE HSCHED_VERBOSE)
endif   ()



if      (HSCHED_MURSER_DEBUG_RUN)
    target_compile_definitions(hsched PRIVATE MURSER_DEBUG_RUN)

endif   ()
