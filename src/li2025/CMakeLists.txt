#   <src/li2025/CMakeLists.txt>
#   ---------------------------
#
#   Builds li2025's programs (external/li2025/), each with our CLI (cli.cpp): li2025-<program>.
#   Their code isn't in this repository: a program is built only once its file is in external/li2025/.
#   Their code gets none of our warnings: it is theirs, compiled as is.


set(LI2025_PROGRAMS MALNS GA GRASP BRKGA)

foreach(program ${LI2025_PROGRAMS})
    if (NOT EXISTS "${PROJECT_SOURCE_DIR}/external/li2025/${program}.cpp")
        continue()
    endif ()

    string(TOLOWER ${program} name)
    set(target "li2025-${name}")

    add_executable(${target}
            "${CMAKE_CURRENT_SOURCE_DIR}/cli.cpp"
            "${PROJECT_SOURCE_DIR}/external/li2025/${program}.cpp"
    )

    target_include_directories(${target} PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}"
    )

    target_include_directories(${target} SYSTEM PRIVATE
            "${PROJECT_SOURCE_DIR}/external/PTAPI/include"  # PTAPI, for the timing patched into their code
            "${PROJECT_SOURCE_DIR}/external/CLI11/"         # CLI11
    )

    target_compile_definitions(${target} PRIVATE LI2025_PROGRAM="${program}")

    set_target_properties(${target} PROPERTIES
            OUTPUT_NAME "${target}"
            RUNTIME_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/bin/cmake-exe
    )

    target_compile_options(${target} PRIVATE
            ${CC_OPTIMIZATION}
    )
endforeach()
