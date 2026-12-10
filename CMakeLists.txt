#   <CMakeLists.txt>
#   ----------------
#
#   Root cmake.
#   Delegates the work to <cmake/CMakeLists.txt>


cmake_minimum_required(VERSION 3.28.3)


project(MURSER VERSION 0.1.0 LANGUAGES C CXX)


set(CMAKE_EXPORT_COMPILE_COMMANDS ON)


# continues elsewhere.
add_subdirectory(cmake)
