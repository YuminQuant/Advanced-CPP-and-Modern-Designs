# Discrete monitoring on common GBM paths

This single-threaded C++11 experiment links the original pricing library at
[5d012b7](https://github.com/YuminQuant/Advanced-CPP-and-Modern-Designs/tree/5d012b7a21cc266cb0b4c63c71aeadc4953e22ed).
Run from the directory containing this README. Supply the engine checkout and,
optionally, its CMake Release build directory (defaults to `build` in the checkout).

```sh
src=/path/to/Advanced-CPP-and-Modern-Designs
cmake -S "$src" -B "$src/build" -DCMAKE_BUILD_TYPE=Release
cmake --build "$src/build"
sh run.sh "$src"
"$src/build/mc" price --scheme exact-gbm --option up-and-out-call --paths 200000 --steps 500 --barrier 120
```

The last command independently reproduces the 500-step, level-120 up-and-out
price and standard error. The study uses the same random streams but accumulates
statistics online across all paths. The CLI merges batch statistics and may
differ at floating-point rounding precision. The archived sample uses GCC
11.4.0 with libstdc++. Normal variate generation can vary across standard
library implementations.

## Controlled comparison

The study uses 200,000 paths, seed 12345, batch size 4,096, initial and strike
prices of 100, one year, 5% continuously compounded interest, 20% volatility
and zero dividends. Each of the 500 equally spaced transitions uses the
library's `GBM::exactStep`. The coarser schedules select every 500th, 250th,
125th, 25th or 5th price. All schedules include time zero and maturity.
Changing the observation dates changes the contract. Every contract has
discrete monitoring, including the one with 500 intervals.

- **barrier.csv** contains up-and-in and up-and-out calls without rebates.
  The six nested grids cross 13 barrier levels. A price equal to or above
  the level counts as a hit. The library evaluates both payoffs on each
  sampled path. The study checks the knock-in payoff against the sampled
  maximum and the sum against the vanilla payoff, throwing on any mismatch.
  `parity_max_abs` is the largest absolute pathwise difference before discounting.
  `loss_vs_quarterly` is the quarterly up-and-out value minus the value for
  the row's schedule. Its standard error uses paired payoff differences.
- **example.csv** illustrates a missed crossing. Path 13 is the first with
  quarterly maximum at most 116, fine-grid maximum at least 122 and terminal
  price above 103. The quarterly flag identifies the five observations,
  including inception. The geometric mean uses all 501 prices. This
  selection applies only to the example. Pricing uses the entire sample.
- **asian.csv** compares the geometric Asian put with its discrete reference
  for the first 100,000 and all 200,000 paths. These samples overlap.
  The z-score is the signed pricing error divided by the Monte Carlo standard
  error. All price estimates and their standard errors are discounted.

## Geometric Asian reference

With m intervals, the log of the geometric mean is the arithmetic mean of
m + 1 log prices. Brownian covariance at two observation dates equals their
earlier time. Summing the covariances gives the log variance v below.

```text
a  = log(S0) + (r - sigma^2 / 2) T / 2
v  = sigma^2 T (2m + 1) / (6 (m + 1))
d2 = (a - log(K)) / sqrt(v)
d1 = d2 + sqrt(v)
P  = exp(-r T) [ K Phi(-d2) - exp(a + v/2) Phi(-d1) ]
```

Phi denotes the standard normal cumulative distribution function.
The reference uses the same observation convention as the pricing kernel.
