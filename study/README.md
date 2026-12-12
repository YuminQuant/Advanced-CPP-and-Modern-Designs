# Monte Carlo option pricing | Yumin Wu

The study contains raw observations, experiment drivers and a dependency-free SVG generator. Source revision 5d012b7a21cc266cb0b4c63c71aeadc4953e22ed is pinned. The independent drivers link the original library. Variance reduction is a separate experiment outside the CLI.

## Run

Use Linux, Git, CMake 3.16+, GCC, libstdc++ and Python 3.10+. Run these commands from a fresh copy of the extracted study. Keep the original archive for comparison as repeat.sh replaces CSVs. The benchmark uses up to 16 workers. To redraw the figures from the supplied measurements alone, run python3 figures.py.

    git clone https://github.com/YuminQuant/Advanced-CPP-and-Modern-Designs.git engine
    git -C engine checkout --detach 5d012b7a21cc266cb0b4c63c71aeadc4953e22ed
    sh repeat.sh engine

Measured on a shared dual-socket AMD EPYC 7763 host under Linux with GCC 11.4.0, CMake 3.22, C++11, -O3 -DNDEBUG and Python 3.10.12. Timing, memory and thread scheduling vary by run. Standard library implementations may generate different normal draws.

## Experiment map

All prices are discounted. Spot and strike 100, one year, no dividends, continuous rate 5%, volatility 20%. The browser demonstration uses a separate implementation.

- convergence/run.py calls the engine price command, one exact GBM transition, European call, one worker, default 4096-path batches. The same 64 seeds (12345 to 12408) recur at all seven sample sizes. Estimates across sizes share random draws. runs.csv has individual prices, absolute and relative errors (fractions), standard errors, normal 95% intervals and CLI-reported seconds excluding process launch. summary.csv uses seed 12345 for the example, RMSE relative to Black–Scholes and coverage across seeds. The reported slope fits log RMSE against log paths with an intercept, with equal weight per size.
- schemes, path, variance and stages include individual notes on the coupled grids, observation conventions, variance reduction and timing overhead.
- perf/run.py compiles a small C++ adapter around mc::simulate. The experiment uses Euler GBM, 100000 paths, 500 steps and seed 12345. The timer covers simulation through discounting. Each contract has one four-worker warmup. Seven rounds randomize the order of the 16 configurations. Each observation runs in its own process without CPU pinning. runs.csv includes the raw contract, worker count, batch size, round, seconds and full-precision price and SE. The program verifies exact equality across repeats and worker counts for each fixed contract and batch size. Different sizes change the streams. summary.csv reports min, median, max and throughput. Speedup divides the one-worker median by the current median for batch size 4096. Efficiency divides speedup by worker count.
- The max_rss_kib field from getrusage may include the launching process high-water mark. For memory comparisons use perf/memory.csv instead. memory.py samples Linux VmHWM about every 10 ms in separate CLI runs and reports the highest value observed after launch. This measures total process resident memory and may miss late peaks.
- figures.py renders the published data charts in figures/. All benchmark graphics use the recorded CSV values. Times on the page are rounded for display.
