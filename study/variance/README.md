# Variance reduction at a fixed simulation budget

This standalone study extends the experiments outside the engine CLI. It
uses the original GBM transition, European call, random number generator
and online moments from
[5d012b7](https://github.com/YuminQuant/Advanced-CPP-and-Modern-Designs/tree/5d012b7a21cc266cb0b4c63c71aeadc4953e22ed).
Run from this directory. Supply the engine checkout and, optionally, its
CMake Release build directory (defaults to `build` in the checkout).

```sh
src=/path/to/Advanced-CPP-and-Modern-Designs
cmake -S "$src" -B "$src/build" -DCMAKE_BUILD_TYPE=Release
cmake --build "$src/build"
sh run.sh "$src"
```

## Design

A one-year European call has spot and strike 100, rate 5%, volatility 20%,
and zero dividends. Each payoff uses a single exact GBM transition to
maturity. The Black-Scholes reference is 10.4505835722.

Each method gets 100,000 terminal draws per replication, counting both
members of each antithetic pair and all pilot draws.

| Method | Pilot transitions | Main independent units | Unit |
| --- | ---: | ---: | --- |
| Plain | 0 | 100,000 | Single |
| Antithetic | 0 | 50,000 | Pair |
| Control | 8,192 | 91,808 | Single |
| Combined | 8,192 | 45,904 | Pair |

Define Y as the discounted call payoff and X as the discounted terminal
stock price minus the initial spot. X has zero expectation under the
model. The control estimator averages Y minus beta times X. An independent
pilot estimates beta by sample covariance of X and Y divided by sample
variance of X. Pilot samples do not enter the final average.

Antithetic estimators use the average of each quantity at a normal shock
and its negative. The combined pilot fits the slope on 4,096 pair means.
Every within-run standard error uses the sample variance of independent
units, so the two correlated payoffs within a pair count once.

## Results and reproducibility

The 96 replications use seeds 25001 through 25096. Each replication
uses common draws across methods with a separate pilot stream. The
Mersenne Twister seed sequences contain the replication seed and stream
index (0 for estimation, 1 for fitting). Results can depend on the
standard library's normal variate generator. The archived build used
GCC 11.4.0 with libstdc++, C++11 and -O3.

- `runs.csv` gives each individual result in execution order. Times in
  milliseconds include stream setup, any pilot, pricing and statistics,
  excluding file output. Each method has one excluded warm-up. Execution
  order rotates with each replication. All runs are single-threaded.
- `summary.csv` gives across-seed means, RMSE versus the reference,
  sample variance of the 96 prices, and median elapsed milliseconds.
  Variance reduction divides plain sample variance by the method's sample
  variance. The efficiency ratio divides the plain variance-time product by
  the method's variance-time product using median times.

These are empirical ratios for this contract and budget. Antithetic
pairing consumes fewer normal variates for the same number of terminal
payoffs. Timings depend on the machine and its load.
