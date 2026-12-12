// Path-level instrumentation for the single-worker GBM / Euler pricing workload.
// This standalone driver mirrors the batch and path loops in MonteCarlo.hpp.
// It checks every run against the original, uninstrumented mc::simulate.
#include "FDM.hpp"
#include "MonteCarlo.hpp"
#include <chrono>
#include <iomanip>
#include <iostream>
#include <memory>

namespace {
using Clock = std::chrono::steady_clock;
using Seconds = std::chrono::duration<double>;
const mc::SimulationConfig config{100., 1., 500, 100000};
const std::uint32_t seed = 12345;
const int batchSize = 4096;
const double rate = 0.05, sigma = 0.20;
struct Step {
    EulerMethod method;
    double operator()(double s, double t, double dt, double dw) {
        return method.advance(s, t, dt, dw);
    }
};
Step makeStep() {
    return Step{EulerMethod(std::make_shared<GBM>(rate,sigma))};
}
struct Breakdown {
    Clock::duration simulation{}, payoff{};
};
mc::SimulationEstimate profiled(const Payoff& payoff, Breakdown& times) {
    mc::detail::validate(config);
    const int count = 1 + (config.paths-1)/batchSize;
    std::vector<mc::detail::PayoffMoments> batches(count);
    for (int k=0; k<count; ++k) {
        auto step = makeStep();
        std::seed_seq batchSeed{seed, static_cast<std::uint32_t>(k)};
        MersenneTwister normal(batchSeed);
        const int paths = std::min(batchSize, config.paths-k*batchSize);
        const double dt = config.maturity/config.timeSteps;
        const double sqrtDt = std::sqrt(dt);
        const bool store = payoff.requiresPath();
        std::vector<double> path;
        if (store) {
            path.resize(config.timeSteps+1);
            path[0] = config.initialPrice;
        }
        mc::detail::PayoffMoments moments;
        for (int i=0; i<paths; ++i) {
            const auto a = Clock::now();
            double price = config.initialPrice;
            for (int j=0; j<config.timeSteps; ++j) {
                price = step(price, j*dt, dt, sqrtDt*normal());
                if (!std::isfinite(price) || price < 0)
                    throw std::runtime_error("Invalid spot");
                if (store) path[j+1] = price;
            }
            const auto b = Clock::now();
            const double value = store ? payoff(path) : payoff(price);
            if (!std::isfinite(value)) throw std::runtime_error("Invalid payoff");
            const auto c = Clock::now();
            moments.add(value);
            times.simulation += b-a;
            times.payoff += c-b;
        }
        batches[k] = moments;
    }
    auto combined = batches.front();
    for (int k=1; k<count; ++k) combined.merge(batches[k]);
    return combined.estimate().discounted(rate,config.maturity);
}
void compare(const char* name, const Payoff& payoff, int repeat) {
    Breakdown times;
    mc::SimulationEstimate baseline{}, actual{};
    double baselineTime = 0, totalTime = 0;
    for (int pass=0; pass<2; ++pass) {
        if ((repeat+pass)%2 == 1) {
            const auto t = Clock::now();
            baseline = mc::simulate(config,makeStep,payoff,seed,1,batchSize)
                     .discounted(rate,config.maturity);
            baselineTime = Seconds(Clock::now()-t).count();
        } else {
            const auto t = Clock::now();
            actual = profiled(payoff,times);
            totalTime = Seconds(Clock::now()-t).count();
        }
    }
    if (baseline.value != actual.value || baseline.standardError != actual.standardError)
        throw std::runtime_error("Instrumented result differs from the original engine");
    const double simulation = Seconds(times.simulation).count();
    const double payoffTime = Seconds(times.payoff).count();
    std::cout << name << ',' << repeat << ',' << actual.value << ',' << actual.standardError
              << ',' << baselineTime << ',' << totalTime << ',' << simulation << ',' << payoffTime
              << ',' << totalTime-simulation-payoffTime << std::endl;
}
} // namespace
int main() {
    std::cout << "contract,repeat,price,standard_error,baseline_seconds,total_seconds,"
                 "simulation_seconds,payoff_seconds,other_seconds\n" << std::setprecision(16);
    for (int n=1; n<=5; ++n) {
        compare("european-call", EuropeanCall(100.), n);
        compare("asian-put", AsianOption(100.,false), n);
    }
}
