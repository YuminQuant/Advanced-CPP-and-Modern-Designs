# Advanced C++ and Modern Designs
Final Project of the QuantNet/Baruch Pre-MFE Advanced CPP course (Advanced C++ and Modern Designs)

# 🚀 Monte Carlo Option Pricing Simulation

Welcome to the **Monte Carlo Option Pricing Simulation** framework! This project is designed to provide a flexible and efficient tool for pricing financial derivatives using Monte Carlo simulations. Whether you're working on European options, Asian options, or Barrier options, this framework has you covered.

## Build and run the examples

The project uses C++11 by default and also builds as C++14. It requires CMake 3.16 or later.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
(cd build && ctest --output-on-failure)
```

[The executable examples in `tests/MonteCarloTests.cpp`](tests/MonteCarloTests.cpp) cover European,
geometric Asian, and discretely monitored barrier payoffs. They also show how to combine
GBM, CEV, and CIR with Euler, Milstein, and the drift-adjusted predictor-corrector scheme.
Pass `-DBUILD_PRICING_DEMO=ON` at configure time to build the original interactive demo as
`mc_demo`.

## Simulation and reproducibility

[The simulation API](Final_Project_P4/MonteCarlo.hpp) accepts a factory for the time-step
callable and a payoff. Each batch creates its own time stepper and Mersenne Twister
engine. The serial kernel evaluates the paths, and the executor distributes independent
batches across workers. The factory and payoff must support concurrent use.

The RNG in the simulation API is invoked as a concrete callable inside the time-step
loop. Terminal-only payoffs avoid a path buffer. Path-dependent payoffs reuse one
buffer per batch. Asian averages and barrier monitoring include the starting price and
all subsequent grid points. An equality counts as touching the barrier. Crossings
between grid points are outside the discrete monitoring convention.

With a fixed seed, batch size, and build, changing the worker count preserves the
sample and reduction order. The result contains the mean payoff and its Monte Carlo
standard error. For a single path the standard error is undefined and returned as NaN.
For a constant rate, call `estimate.discounted(rate, maturity)` to discount both
quantities. The standard error measures sampling uncertainty. Time discretization and
discrete barrier monitoring can introduce additional error.

For GBM, `GBM::exactStep` samples the lognormal transition between grid points.
Milstein uses analytic diffusion corrections for the built-in GBM, CEV, and CIR
models. Custom models have a numerical fallback. The explicit time steppers can
produce invalid states for some parameters and time steps. The simulation reports
such paths as errors.

## Measure scaling

```sh
./build/mc_benchmark 8 100000 3
```

The arguments set the maximum worker count, the number of paths, and the number of runs
per worker count. The benchmark uses 500 time steps, tests both a terminal-only and a
path-dependent payoff, and reports median elapsed time, paths per second, and speedup
relative to one worker. Match the maximum worker count to the CPUs available to the
process and use the results to choose a worker count for the workload.

## 📧 Contact

For any inquiries or support, please reach out to us at [devinwym1022@outlook.com](mailto:devinwym1022@outlook.com).

## ⚠️ Copyright
Please do not plagiarize and claim this as your own work. Kindly adhere to the QuantNet/Baruch Pre-MFE Grading Policy. Respect for intellectual property and academic integrity is paramount. Thank you for your understanding and cooperation. 🙏
