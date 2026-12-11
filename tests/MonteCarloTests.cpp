#include "FDM.hpp"
#include "MCSolver.hpp"
#include "MonteCarlo.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

template <class Exception, class Function>
void requireThrows(const Function& function, const char* message)
{
    try
    {
        function();
    }
    catch (const Exception&)
    {
        return;
    }
    throw std::runtime_error(message);
}

template <class Scheme>
struct Step
{
    explicit Step(std::shared_ptr<SDE> model) : scheme(model) {}

    double operator()(double price, double time, double dt, double dW)
    {
        return scheme.advance(price, time, dt, dW);
    }

    Scheme scheme;
};

void testPayoffs()
{
    const std::vector<double> upPath{100.0, 115.0, 105.0};
    require(EuropeanCall(100.0)(upPath) == 5.0, "European call should use the terminal price.");
    require(EuropeanPut(110.0)(upPath) == 5.0, "European put should use the terminal price.");
    require(std::abs(AsianOption(80.0, true)({100.0, 64.0, 100.0}) -
                     (std::cbrt(100.0 * 64.0 * 100.0) - 80.0)) < 1e-12,
            "Asian payoff should use the geometric average of all observation points.");

    const BarrierOption upAndIn(100.0, 115.0, true, true, true);
    const BarrierOption upAndOut(100.0, 115.0, true, true, false);
    require(upAndIn(upPath) == 5.0 && upAndOut(upPath) == 0.0,
            "An intermediate touch should activate knock-in and deactivate knock-out.");
    require(upAndIn({100.0, 114.0, 105.0}) == 0.0 && upAndOut({100.0, 114.0, 105.0}) == 5.0,
            "A path below an up barrier should leave knock-out active.");
    const BarrierOption downAndIn(110.0, 95.0, false, false, true);
    require(downAndIn({100.0, 94.0, 105.0}) == 5.0, "A down barrier should detect a drop and recovery.");
    require(downAndIn({95.0, 100.0, 105.0}) == 5.0, "The initial price is an observation point.");
}

void testDeterministicSimulation()
{
    const auto makeStep = [] {
        return [](double price, double time, double, double) {
            return price + (time == 0.0 ? 15.0 : -10.0);
        };
    };
    const mc::SimulationConfig config{100.0, 1.0, 2, 37};
    const BarrierOption barrier(100.0, 110.0, true, true, true);
    const auto deterministic = mc::simulate(config, makeStep, barrier, 42, 8, 5);
    require(deterministic.value == 5.0 && deterministic.standardError == 0.0,
            "Barrier simulation should monitor the full path and include the last partial batch.");
    const auto singlePath = mc::simulate({100.0, 1.0, 2, 1}, makeStep, barrier, 42, 20);
    require(singlePath.value == 5.0 && std::isnan(singlePath.standardError),
            "A single path should run when more workers are requested than batches.");

    class FixedNormal : public RNG
    {
    public:
        double generate() override { return 0.0; }
    };
    const auto model = std::make_shared<GBM>(0.05, 0.2);
    MCSolver legacy(std::make_tuple(model, std::make_shared<EulerMethod>(model),
                                  std::make_shared<FixedNormal>(), std::make_shared<EuropeanCall>(100.0),
                                  100.0, 1.0, 1, 3));
    require(legacy.solve() == 5.0, "The original serial entry point should support custom RNGs.");
}

void testSeededPricing()
{
    const auto makeStep = [] {
        const GBM model(0.05, 0.20);
        return [model](double price, double, double dt, double dW) {
            return model.exactStep(price, dt, dW);
        };
    };
    const mc::SimulationConfig config{100.0, 1.0, 1, 65539};
    const EuropeanCall payoff(100.0);

    const auto serial = mc::simulate(config, makeStep, payoff, 12345);
    for (int workers : {2, 4})
    {
        const auto parallel = mc::simulate(config, makeStep, payoff, 12345, workers);
        require(serial.value == parallel.value && serial.standardError == parallel.standardError,
                "The estimate should be identical across worker counts.");
    }
    require(serial.value != mc::simulate(config, makeStep, payoff, 54321).value,
            "Changing the seed should produce a different sample.");

    const auto discounted = serial.discounted(0.05, config.maturity);
    require(discounted.standardError > 0.0 &&
                std::abs(discounted.value - 10.45058357) < 5 * discounted.standardError,
            "The estimate should agree with Black-Scholes within five simulation standard errors.");
}

void testModelAndSchemeExamples()
{
    const mc::SimulationConfig config{100.0, 1.0, 32, 19};
    const AsianOption payoff(110.0, false);
    const auto milstein = [] { return Step<MilsteinMethod>(std::make_shared<CEV>(0.05, 0.2, 0.5)); };
    const auto predictorCorrector = [] {
        return Step<DriftAdjustedPredictorCorrector>(std::make_shared<CIR>(0.1, 0.2, 0.3));
    };
    const double cev = mc::simulate(config, milstein, payoff, 42).value;
    const double cir = mc::simulate(config, predictorCorrector, payoff, 42).value;
    require(std::isfinite(cev) && cev > 0.0, "CEV and Milstein should work with Asian payoffs.");
    require(std::isfinite(cir) && cir > 0.0, "CIR and predictor-corrector should work with Asian payoffs.");
}

void testNumericalMethods()
{
    const auto gbm = std::make_shared<GBM>(0.05, 0.2);
    require(std::abs(gbm->exactStep(100.0, 1.0, 0.0) - 100.0 * std::exp(0.03)) < 1e-12,
            "The exact GBM step should use the lognormal drift.");
    require(std::abs(MilsteinMethod(gbm).advance(100.0, 0.0, 1.0, 0.0) - 103.0) < 1e-12,
            "The GBM Milstein step should use the analytic diffusion correction.");
    CEV cevModel(0.05, 0.2, 0.5);
    CIR cirModel(0.1, 0.2, 0.3);
    require(std::abs(cevModel.diffusionTimesDerivative(0.0, 0.0, 0.0) - 0.02) < 1e-12 &&
                std::abs(cirModel.diffusionTimesDerivative(0.0, 0.0, 0.0) - 0.045) < 1e-12,
            "Square-root diffusions have a finite Milstein correction at zero.");

    mc::detail::PayoffMoments left;
    mc::detail::PayoffMoments right;
    left.add(1.0);
    left.add(2.0);
    right.add(3.0);
    left.merge(right);
    const auto estimate = left.estimate();
    require(estimate.value == 2.0 && std::abs(estimate.standardError - std::sqrt(1.0 / 3.0)) < 1e-12,
            "Batch statistics should reproduce the sample mean and standard error.");
}

void testErrors()
{
    const auto makeStep = [] {
        return [](double price, double, double, double) { return price; };
    };
    const auto badStep = [] {
        return [](double, double, double, double) { return std::numeric_limits<double>::quiet_NaN(); };
    };
    const mc::SimulationConfig config{100.0, 1.0, 2, 11};
    const EuropeanCall payoff(100.0);
    requireThrows<std::invalid_argument>(
        [&] { mc::simulate({100.0, 1.0, 0, 11}, makeStep, payoff, 0); },
        "Zero time steps should be rejected.");
    requireThrows<std::invalid_argument>(
        [&] { mc::simulate(config, makeStep, payoff, 0, 0); },
        "Zero workers should be rejected.");
    requireThrows<std::invalid_argument>(
        [&] { mc::simulate(config, makeStep, payoff, 0, 1, 0); },
        "Zero batch size should be rejected.");
    requireThrows<std::runtime_error>(
        [&] { mc::simulate(config, badStep, payoff, 0); },
        "Non-finite simulated prices should be rejected.");
    requireThrows<std::runtime_error>(
        [] {
            mc::detail::parallelFor(2, 2, [](std::size_t index) {
                if (index == 1)
                    throw std::runtime_error("Worker failed.");
            });
        },
        "Worker exceptions should reach the caller.");
}

} // namespace

int main()
{
    const struct { const char* name; void (*run)(); } tests[] = {
        {"option payoffs", testPayoffs},
        {"deterministic paths and legacy solver", testDeterministicSimulation},
        {"seeded pricing and scheduling", testSeededPricing},
        {"model and scheme examples", testModelAndSchemeExamples},
        {"numerical methods and payoff statistics", testNumericalMethods},
        {"invalid inputs and worker errors", testErrors},
    };

    for (const auto& test : tests)
    {
        try
        {
            test.run();
            std::cout << "PASS " << test.name << '\n';
        }
        catch (const std::exception& error)
        {
            std::cerr << "FAIL " << test.name << " — " << error.what() << '\n';
            return 1;
        }
    }
}
