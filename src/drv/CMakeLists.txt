#   <src/drv/CMakeLists.txt>
#   ------------------------
#
#   Builds the executables.


# wildcard.
file(GLOB_RECURSE DRV_SOURCES_C CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.c")


# -> executables.
#add_executable(drv ${DRV_SOURCES_C})
foreach(src ${DRV_SOURCES_C})
    get_filename_component(name ${src} NAME_WE)

    add_executable(${name} ${src})

    target_link_libraries(${name} PRIVATE
            project_include
            hsched
    )

    set_target_properties(${name} PROPERTIES
            OUTPUT_NAME "${name}"
            RUNTIME_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/bin/cmake-exe
    )


    target_compile_options(${name} PRIVATE
            ${CC_WARNINGS}
            ${CC_OPTIMIZATION}
            ${CC_RPATH}
    )
endforeach()



file(GLOB_RECURSE DRV_SOURCES_CXX CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
foreach(src ${DRV_SOURCES_CXX})
    get_filename_component(name ${src} NAME_WE)

    add_executable(${name} ${src})

    target_link_libraries(${name} PRIVATE
            project_include
            hsched
    )

    # C++ drivers reach into MURSER internals (e.g. "MURSER/murser.hpp").
    target_include_directories(${name} PRIVATE
            "${PROJECT_SOURCE_DIR}/src"
    )

    target_include_directories(${name} SYSTEM PRIVATE
            "${PROJECT_SOURCE_DIR}/external/PTAPI/include"  # PTAPI
            "${PROJECT_SOURCE_DIR}/external/CLI11/"         # CLI11
    )

    set_target_properties(${name} PROPERTIES
            OUTPUT_NAME "${name}"
            RUNTIME_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/bin/cmake-exe
    )


    target_compile_options(${name} PRIVATE
            ${CXX_WARNINGS}
            ${CXX_OPTIMIZATION}
            ${CXX_RPATH}
    )
endforeach()

