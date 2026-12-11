#include "FDM.hpp"
#include "MonteCarlo.hpp"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

struct EulerStep
{
    EulerMethod method{std::make_shared<GBM>(0.05, 0.2)};

    double operator()(double price, double time, double dt, double dW)
    {
        return method.advance(price, time, dt, dW);
    }
};

void benchmark(const char* name, const Payoff& payoff, const mc::SimulationConfig& config,
               int maxWorkers, int repeats)
{
    const auto makeStep = [] { return EulerStep{}; };
    const auto seed = 12345u;
    mc::SimulationEstimate reference{};
    double serialTime = 0.0;

    std::cout << name << "\nworkers,median_seconds,paths_per_second,speedup,mean_payoff,standard_error\n";
    for (int workers = 1;; workers = workers > maxWorkers / 2 ? maxWorkers : workers * 2)
    {
        std::vector<double> durations;
        mc::SimulationEstimate result{};
        for (int repeat = 0; repeat < repeats; ++repeat)
        {
            const auto start = std::chrono::steady_clock::now();
            result = mc::simulate(config, makeStep, payoff, seed, workers);
            durations.push_back(std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
            if (workers == 1 && repeat == 0)
                reference = result;
            else if (result.value != reference.value ||
                     (config.paths > 1 && result.standardError != reference.standardError))
                throw std::runtime_error("Simulation result changed across runs.");
        }

        std::sort(durations.begin(), durations.end());
        const double median = (durations[(repeats - 1) / 2] + durations[repeats / 2]) / 2.0;
        if (workers == 1)
            serialTime = median;
        std::cout << workers << ',' << median << ',' << config.paths / median << ','
                  << serialTime / median << ',' << result.value << ',' << result.standardError << '\n';
        if (workers == maxWorkers)
            break;
    }
}

} // namespace

int main(int argc, char* argv[])
{
    try
    {
        const int maxWorkers = argc > 1 ? std::stoi(argv[1]) : 1;
        const int paths = argc > 2 ? std::stoi(argv[2]) : 100000;
        const int repeats = argc > 3 ? std::stoi(argv[3]) : 3;
        if (argc > 4 || maxWorkers <= 0 || paths <= 0 || repeats <= 0)
            throw std::invalid_argument("Usage: mc_benchmark [max_workers] [paths] [repeats]");

        constexpr int timeSteps = 500;
        const mc::SimulationConfig config{100.0, 1.0, timeSteps, paths};
        std::cout << std::setprecision(9)
                  << paths << " paths, " << timeSteps << " steps, " << repeats << " runs\n";
        benchmark("European call", EuropeanCall(100.0), config, maxWorkers, repeats);
        benchmark("Asian put", AsianOption(100.0, false), config, maxWorkers, repeats);
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
