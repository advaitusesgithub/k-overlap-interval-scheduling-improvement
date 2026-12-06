cmake_minimum_required(VERSION 3.16)
project(k_overlap_interval_scheduling CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
add_compile_options(-Wall -Wextra)

set(ENGINE_SRC
  cpp/src/sweep_line.cpp
  cpp/src/greedy.cpp
  cpp/src/brute_force.cpp
  cpp/src/dp.cpp
  cpp/src/conflict_graph.cpp
  cpp/src/search_b.cpp
  cpp/src/dp_b.cpp
  cpp/src/flow.cpp)

add_library(engine_core STATIC ${ENGINE_SRC})
target_include_directories(engine_core PUBLIC cpp/include)

add_executable(engine cpp/src/main.cpp)
target_link_libraries(engine engine_core)

add_executable(run_tests tests/run_tests.cpp)
target_link_libraries(run_tests engine_core)

add_executable(run_tests_b tests/run_tests_b.cpp)
target_link_libraries(run_tests_b engine_core)

add_executable(gen cpp/src/gen.cpp)
target_link_libraries(gen engine_core)

add_executable(bench cpp/src/bench.cpp)
target_link_libraries(bench engine_core)

add_executable(run_tests_gen tests/run_tests_gen.cpp)
target_link_libraries(run_tests_gen engine_core)

add_executable(run_tests_dp tests/run_tests_dp.cpp)
target_link_libraries(run_tests_dp engine_core)

add_executable(run_tests_flow tests/run_tests_flow.cpp)
target_link_libraries(run_tests_flow engine_core)
