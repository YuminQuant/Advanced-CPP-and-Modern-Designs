# Monte Carlo Option Pricing in C++

Price European, geometric Asian, and discretely monitored barrier options with a reproducible Monte Carlo engine. Final project for the QuantNet / Baruch Pre-MFE Advanced C++ course.

## Reproducible experiments

[Read the study](study/README.md) · [Download the experiment pack](docs/study.zip?raw=true) · [Explore the interactive case study](https://yuminquant.github.io/projects/monte-carlo.html)

The [study directory](study/) contains the experiment drivers, raw CSVs and plotting code for sampling error, time discretization, barrier monitoring, variance reduction and parallel performance. The published measurements use [engine revision 5d012b7](https://github.com/YuminQuant/Advanced-CPP-and-Modern-Designs/tree/5d012b7a21cc266cb0b4c63c71aeadc4953e22ed). To reproduce them without overwriting the archived data, extract the ZIP into a fresh directory and follow its README.

## Pricing results

| Contract | Discounted price | Monte Carlo standard error | Analytic reference |
| --- | ---: | ---: | ---: |
| European call | 10.47086 | 0.04663 | 10.45058 (Black–Scholes) |
| Geometric Asian put | 3.47842 | 0.01715 | — |

*GBM + Euler, spot and strike 100, maturity 1 year, rate 5%, volatility 20%, 100,000 paths, 500 steps, seed 12345. Prices and standard errors are discounted at 5%. The standard error measures sampling uncertainty.*

**Barrier example.** On the path `100 → 115 → 105`, an up-and-in call with strike 100 and barrier 115 pays 5 at maturity. The corresponding up-and-out call pays 0. Monitoring includes the starting point and every grid point, and touching the barrier counts as a hit.

## Architecture

### UML class diagram

The original builder and mediator use the solver to connect interchangeable model, stepper, RNG, and payoff classes. [Course report, figures 1–8](MC%20Final%20Project.pdf#page=3)

```mermaid
classDiagram
    direction LR
    MCMediator ..> SimulationBuilder : builds from
    MCMediator --> MCSolver : runs
    MCSolver --> FDM : steps
    MCSolver --> RNG : samples
    MCSolver --> Payoff : evaluates
    FDM --> SDE : uses
    FDM <|-- EulerMethod
    SDE <|-- GBM
    RNG <|-- MersenneTwister
    Payoff <|-- EuropeanCall
    Payoff <|-- AsianOption
    Payoff <|-- BarrierOption
```

| Component | Implementations |
| --- | --- |
| Model | GBM, CEV, CIR |
| Time stepping | Euler, Milstein, drift-adjusted predictor–corrector, exact GBM transition |
| Payoff | European call/put, geometric Asian call/put, up/down knock-in and knock-out |

### Parallel simulation

[`mc::simulate`](Final_Project_P4/MonteCarlo.hpp) uses the same path kernel with one or more workers.

```mermaid
flowchart TD
    A["Configuration, payoff, and seed"] --> B["Split into fixed batches"]
    B --> C["Simulate batches independently, each with its own stepper and RNG"]
    C --> D["Merge batch statistics in order"]
    D --> E["Mean payoff and standard error"]
```

## Performance

**3.81× speedup with 4 workers** for both contracts in this benchmark.

![Horizontal bar chart of median pricing time with 1, 2, and 4 workers. European call takes 2.058, 1.045, and 0.540 seconds. Geometric Asian put takes 2.329, 1.185, and 0.611 seconds.](docs/images/worker-scaling.svg)

*xz336, C++11 Release build. Median of 3 runs per contract and worker count, using the pricing setup above. Speedup is relative to one worker.*

| Design choice | Effect |
| --- | --- |
| Independent batches | Each batch owns its stepper and RNG, so workers can simulate paths independently. |
| Payoff-specific path storage | European payoffs use the terminal price. Path-dependent payoffs reuse one buffer per batch. |
| Concrete RNG callable | The time-step loop calls the Mersenne Twister callable directly. |
| Fixed seeds and merge order | The estimate and standard error are identical across worker counts for the same build, seed, and batch size. |

## Run the CLI

Use CMake 3.16+ and a C++11 or C++14 compiler.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/mc price --option european-call --paths 100000 --steps 500 --workers 4
./build/mc benchmark --paths 100000 --steps 500 --max-workers 4 --repeats 3
```

- `price` prints the discounted price, standard error, and elapsed seconds. Use `--model` and `--scheme` to select the simulation method.
- `benchmark` reproduces the GBM/Euler workload above and outputs wall-clock timings and undiscounted payoff statistics.
- Run `./build/mc --help` for all options. Configure with `-DCMAKE_CXX_STANDARD=14` for C++14.

## Contact and attribution

[devinwym1022@outlook.com](mailto:devinwym1022@outlook.com)

Please do not plagiarize or claim this as your own work. Follow the QuantNet/Baruch Pre-MFE Grading Policy.
