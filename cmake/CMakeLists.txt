#   <cmake/CMakeLists.txt>
#   ----------------------
#
#   Joins together every other cmake in the hierarchy.
#

include_guard(GLOBAL)


#
#   Project & localization
#

set(PROJECT_INCLUDE_DIR "${PROJECT_SOURCE_DIR}/include")

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/bin/cmake-exe")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/bin/cmake-exe")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/bin/cmake-exe")

add_library(project_include INTERFACE)
target_include_directories(project_include INTERFACE "${PROJECT_INCLUDE_DIR}")



#
#   Forwarding >>>
#

include("${CMAKE_CURRENT_LIST_DIR}/flags.cmake")


add_subdirectory("${PROJECT_SOURCE_DIR}/src/MURSER" "${CMAKE_BINARY_DIR}/bin/MURSER")
add_subdirectory("${PROJECT_SOURCE_DIR}/src/drv" "${CMAKE_BINARY_DIR}/bin/DRV/")

# li2025's programs, only once their code is in external/li2025/ (scripts/fetch-li2025.sh).
add_subdirectory("${PROJECT_SOURCE_DIR}/src/li2025" "${CMAKE_BINARY_DIR}/bin/LI2025/")
