#ifndef MONTE_CARLO_HPP
#define MONTE_CARLO_HPP

#include "ParallelFor.hpp"
#include "Payoff.hpp"
#include "RNG.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

namespace mc {

struct SimulationConfig
{
    double initialPrice;
    double maturity;
    int timeSteps;
    int paths;
};

struct SimulationEstimate
{
    double value;
    double standardError;

    SimulationEstimate discounted(double rate, double maturity) const
    {
        if (!std::isfinite(rate) || !std::isfinite(maturity) || maturity < 0)
            throw std::invalid_argument("Discounting requires a finite rate and nonnegative finite maturity.");
        const double factor = std::exp(-rate * maturity);
        const double discountedValue = value * factor;
        const double discountedError = standardError * factor;
        if (!std::isfinite(discountedValue) || std::isinf(discountedError))
            throw std::overflow_error("Discounted estimate is outside the representable range.");
        return {discountedValue, discountedError};
    }
};

namespace detail {

struct PayoffMoments
{
    int count = 0;
    double mean = 0;
    double squaredDeviation = 0;

    void add(double value)
    {
        ++count;
        const double delta = value - mean;
        mean += delta / count;
        squaredDeviation += delta * (value - mean);
    }

    void merge(const PayoffMoments& batch)
    {
        const int total = count + batch.count;
        const double weight = static_cast<double>(batch.count) / total;
        const double delta = batch.mean - mean;
        squaredDeviation += batch.squaredDeviation + delta * (delta * weight * count);
        mean += delta * weight;
        count = total;
    }

    SimulationEstimate estimate() const
    {
        if (!std::isfinite(mean) || !std::isfinite(squaredDeviation))
            throw std::overflow_error("Payoff statistics are outside the representable range.");
        const double error = count > 1
            ? std::sqrt(std::max(0.0, squaredDeviation) / (count - 1) / count)
            : std::numeric_limits<double>::quiet_NaN();
        return {mean, error};
    }
};

inline void validate(const SimulationConfig& config)
{
    if (!std::isfinite(config.initialPrice) || config.initialPrice <= 0 ||
        !std::isfinite(config.maturity) || config.maturity <= 0 ||
        config.timeSteps <= 0 || config.paths <= 0)
        throw std::invalid_argument("Initial price, maturity, time steps and path count must be positive and finite.");

    if (config.maturity / config.timeSteps == 0)
        throw std::invalid_argument("Time step is too small to represent.");
}

template <class Step, class NextNormal>
PayoffMoments samplePayoffs(const SimulationConfig& config, int paths, Step& step,
                            NextNormal& nextNormal, const Payoff& payoff)
{
    const double dt = config.maturity / config.timeSteps;
    const double sqrtDt = std::sqrt(dt);
    const bool needsPath = payoff.requiresPath();
    std::vector<double> path;
    if (needsPath)
    {
        path.resize(static_cast<std::size_t>(config.timeSteps) + 1);
        path.front() = config.initialPrice;
    }

    PayoffMoments moments;
    for (int simulation = 0; simulation < paths; ++simulation)
    {
        double price = config.initialPrice;
        for (int timeStep = 0; timeStep < config.timeSteps; ++timeStep)
        {
            price = step(price, timeStep * dt, dt, sqrtDt * nextNormal());
            if (!std::isfinite(price) || price < 0)
                throw std::runtime_error("Invalid asset price encountered during simulation.");
            if (needsPath)
                path[static_cast<std::size_t>(timeStep) + 1] = price;
        }
        const double value = needsPath ? payoff(path) : payoff(price);
        if (!std::isfinite(value))
            throw std::runtime_error("Non-finite payoff encountered during simulation.");
        moments.add(value);
    }
    return moments;
}

} // namespace detail

// makeStep creates independent simulation state per batch. The factory and payoff
// may be called concurrently and must be safe for concurrent use.
// With a fixed seed, batch size and build, the result is independent of worker count.
template <class MakeStep>
SimulationEstimate simulate(const SimulationConfig& config, const MakeStep& makeStep,
                            const Payoff& payoff, std::uint32_t seed, int workers = 1,
                            int batchSize = 4096)
{
    detail::validate(config);
    if (workers <= 0 || batchSize <= 0)
        throw std::invalid_argument("Worker count and batch size must be positive.");

    const auto batchCount = static_cast<std::size_t>(1 + (config.paths - 1) / batchSize);
    std::vector<detail::PayoffMoments> batches(batchCount);
    detail::parallelFor(batchCount, static_cast<std::size_t>(workers), [&](std::size_t batch) {
        auto step = makeStep();
        std::seed_seq batchSeed{seed, static_cast<std::uint32_t>(batch)};
        MersenneTwister nextNormal(batchSeed);
        const int paths = std::min(batchSize, config.paths - static_cast<int>(batch) * batchSize);
        batches[batch] = detail::samplePayoffs(config, paths, step, nextNormal, payoff);
    });

    auto combined = batches.front();
    for (std::size_t batch = 1; batch < batchCount; ++batch)
        combined.merge(batches[batch]);
    return combined.estimate();
}

} // namespace mc

#endif
