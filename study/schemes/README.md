# Coupled time discretization experiment

This standalone driver links the unmodified [pricing library](https://github.com/YuminQuant/Advanced-CPP-and-Modern-Designs/tree/5d012b7a21cc266cb0b4c63c71aeadc4953e22ed). It calls the C++ Euler, Milstein and drift-adjusted predictor–corrector steppers and GBM::exactStep on identical Brownian increments.

## Reproduce

Run from this directory with Git, CMake 3.16+, GCC and Python 3.8+ on Linux. The command writes a fresh CSV next to the original. Compare the two files excluding the last column. To analyze the new file, substitute its name in fit.py.

```sh
git clone https://github.com/YuminQuant/Advanced-CPP-and-Modern-Designs.git engine
git -C engine checkout --detach 5d012b7a21cc266cb0b4c63c71aeadc4953e22ed
cmake -S engine -B engine/build -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=11
cmake --build engine/build --target mc_pricing
g++ -std=c++11 -O3 -DNDEBUG -Iengine/Final_Project_P4 schemes.cpp engine/build/libmc_pricing.a -pthread -o study
./study > repeat.csv
python3 fit.py
```

The published run used GCC 11.4.0 with libstdc++, C++11, -O3 and -DNDEBUG on Linux. Normal variates depend on the standard library implementation.

## Study design

- European call under risk-neutral GBM with spot 100, strike 100, maturity 1 year, rate 0.05, volatility 0.20 and no dividends.
- One MersenneTwister stream seeded directly with 12345 supplies 262,144 paths in blocks of 256. This stream differs from the command-line engine's batch-seeded streams.
- Each path starts on a grid of 1,024 steps. Pairwise sums of adjacent Brownian increments generate nested grids down to 4 steps. The same increments drive all four schemes on each grid.
- Predictor–corrector averages the drift before and after an Euler prediction and leaves diffusion evaluated at the start of the step.
- On each grid the matched reference follows the exact GBM transition. Its payoff average is still a Monte Carlo estimate subject to sampling error. Comparing pathwise differences cancels much of the sampling noise.

## Reading schemes.csv

- **terminal_rmse** equals the square root of the mean squared difference in the final asset level between the scheme and exact GBM. It is measured in spot units. The fitted strong order is the negative slope of log RMSE on log step count over all nine grids, with an intercept and equal grid weights. The exact reference has zero error by construction and is excluded from this fit.
- **call_price** is the sample mean of the discounted positive part of the terminal price minus the strike.
- **call_bias** is the estimated weak error in price units. Each path contributes its discounted call payoff under the chosen scheme minus the discounted payoff under exact GBM. The column reports the mean of these signed differences.
- **paired_se** is the sample standard deviation of those differences divided by the square root of the number of paths. The approximate 95% intervals printed by fit.py use 1.96 standard errors either side of the mean. Each interval applies to one method at one grid size. Results across grids are correlated.
- **seconds** is the cumulative wall time of the single-threaded stepping loops across all blocks for one grid and method, timed with steady_clock. This includes reading the precomputed increments and writing terminal prices. It excludes random generation, grid coarsening, payoff calculations and statistical aggregation. Method order rotates within each grid across blocks. Each reported time is a single observation on a shared machine and will vary between runs.

## Interpretation

At 64 steps, Milstein reduced terminal RMSE by a factor of about 20.7 relative to Euler. Its estimated call bias had a larger magnitude. Squaring terminal errors penalizes every path, while the option price averages signed payoff differences on paths where at least one call finishes in the money. At 256 steps and above, both Euler and predictor–corrector intervals include zero. These data do not resolve their weak orders on the finest grids.
