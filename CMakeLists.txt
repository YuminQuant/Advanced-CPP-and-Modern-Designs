cmake_minimum_required(VERSION 3.16)
project(MonteCarloPricing LANGUAGES CXX)

if(NOT DEFINED CMAKE_CXX_STANDARD)
    set(CMAKE_CXX_STANDARD 11)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_library(mc_pricing
    Final_Project_P4/FDM.cpp
    Final_Project_P4/MCMediator.cpp
    Final_Project_P4/MCSolver.cpp
    Final_Project_P4/Payoff.cpp
    Final_Project_P4/RNG.cpp
    Final_Project_P4/SDE.cpp
    Final_Project_P4/SimulationBuilder.cpp
)
target_include_directories(mc_pricing PUBLIC Final_Project_P4)
target_link_libraries(mc_pricing PUBLIC Threads::Threads)

include(CTest)
if(BUILD_TESTING)
    add_executable(mc_tests tests/MonteCarloTests.cpp)
    target_link_libraries(mc_tests PRIVATE mc_pricing)
    add_test(NAME monte_carlo COMMAND mc_tests)
endif()

add_executable(mc_benchmark benchmarks/MonteCarloBenchmark.cpp)
target_link_libraries(mc_benchmark PRIVATE mc_pricing)

option(BUILD_PRICING_DEMO "Build the original interactive pricing demo" OFF)
if(BUILD_PRICING_DEMO)
    add_executable(mc_demo Final_Project_P4/main.cpp Final_Project_P4/StopWatch.cpp)
    target_link_libraries(mc_demo PRIVATE mc_pricing)
endif()
