#!/bin/sh
set -eu
src=${1:?Specify the path to the engine source}
build=${2:-"$src/build"}
c++ -O3 -DNDEBUG -std=c++11 -I"$src/Final_Project_P4" study.cpp "$build/libmc_pricing.a" -pthread -o variance-study
./variance-study
