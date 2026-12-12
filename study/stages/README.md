# A single-worker timing breakdown

This standalone experiment profiles the GBM / Euler path kernel in the [C++ pricing project](https://github.com/YuminQuant/Advanced-CPP-and-Modern-Designs/tree/5d012b7a21cc266cb0b4c63c71aeadc4953e22ed). It mirrors the single-worker batch and path loops in MonteCarlo.hpp with additional clock reads, retaining the original model, Euler step, random generator, payoff, online moments, merge and discount routines.

## Reproduce

Run from this directory with Git, CMake 3.16+, GCC and Python 3.8+ on Linux. The C++ program writes fresh measurements to repeat.csv. The Python script summarizes the published stages.csv.

```sh
git clone https://github.com/YuminQuant/Advanced-CPP-and-Modern-Designs.git engine
git -C engine checkout --detach 5d012b7a21cc266cb0b4c63c71aeadc4953e22ed
cmake -S engine -B engine/build -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=11
cmake --build engine/build --target mc_pricing
g++ -std=c++11 -O3 -DNDEBUG -Iengine/Final_Project_P4 stages.cpp engine/build/libmc_pricing.a -pthread -o study
./study > repeat.csv
python3 summary.py
```

## Measurement

- GCC 11.4.0 with libstdc++ on Linux, one worker, 100,000 paths, 500 time steps, seed 12345, batches of 4,096. Spot and strike 100, maturity one year, risk-free rate 5%, volatility 20%, no dividends. The geometric Asian put averages 501 observations including inception.
- For each of five repeats per contract the program alternates the order of a reference run of mc::simulate and an instrumented run, starting with the reference on odd repeats. It requires exact equality of both the discounted price and discounted standard error before printing the pair.
- **baseline_seconds** covers the uninstrumented engine and discounting. **total_seconds** is a separate profile of the matching workload, including instrumentation and discounting. Times use std::chrono::steady_clock.
- **simulation_seconds** covers in-path normal generation, Euler steps, price checks and writes to the reusable Asian path buffer where applicable.
- **payoff_seconds** covers the payoff and its finiteness check. Three clock reads per path introduce overhead, which can dominate the very short European payoff interval.
- **other_seconds** is the remaining instrumented time. It includes batch setup and seeding, moments, final reduction, discounting, loop and timing overhead. The experiment does not isolate reduction cost.
- summary.py selects the run with the median instrumented total for each contract and divides each component by that same total. The five reference timings have their own median. The differences between paired runs also reflect shared-machine noise and compiler optimization, so they cannot isolate clock overhead. Single-worker stage shares need not hold in a parallel run.
