#include "FDM.hpp"
#include "MonteCarlo.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using Flags = std::map<std::string, std::string>;

void printUsage()
{
    std::cout << R"(Usage:
  mc price [options]
  mc benchmark [options]

Shared options:
  --paths N          Monte Carlo paths (100000)
  --steps N          Time steps (500)
  --seed N           Unsigned 32-bit seed (12345)

Price options:
  --option NAME      european-call (default), european-put, asian-call, asian-put,
                     or {up,down}-and-{in,out}-{call,put}
  --spot X           Initial price (100)
  --strike X         Strike price (100)
  --maturity X       Maturity in years (1)
  --rate X           Constant discount rate and GBM/CEV drift (0.05)
  --volatility X     Diffusion coefficient (0.2)
  --barrier X        Barrier level for barrier options (110)
  --workers N        Worker count (1)
  --model NAME       gbm (default), cev, or cir
  --scheme NAME      euler (default), milstein, predictor-corrector, or exact-gbm
  --gamma X          CEV elasticity (0.5)
  --kappa X          CIR mean reversion speed (0.1)
  --theta X          CIR long-run mean (0.2)

Benchmark options:
  --max-workers N    Maximum worker count for the GBM/Euler benchmark (4)
  --repeats N        Runs per worker count (3)
)";
}

Flags parseFlags(int argc, char* argv[])
{
    Flags flags;
    for (int index = 2; index < argc; index += 2)
    {
        const std::string name = argv[index];
        if (name.compare(0, 2, "--") != 0)
            throw std::invalid_argument("Expected an option name, got '" + name + "'.");
        if (index + 1 == argc || std::string(argv[index + 1]).compare(0, 2, "--") == 0)
            throw std::invalid_argument("Missing value for " + name + ".");
        if (!flags.emplace(name, argv[index + 1]).second)
            throw std::invalid_argument("Duplicate option " + name + ".");
    }
    return flags;
}

std::string takeFlag(Flags& flags, const std::string& name, const std::string& fallback)
{
    const auto entry = flags.find(name);
    if (entry == flags.end())
        return fallback;
    const std::string value = entry->second;
    flags.erase(entry);
    return value;
}

unsigned long takeInteger(Flags& flags, const std::string& name, unsigned long fallback,
                          unsigned long minimum, unsigned long maximum)
{
    const auto text = takeFlag(flags, name, std::to_string(fallback));
    if (text.empty() || text.find_first_not_of("0123456789") != std::string::npos)
        throw std::invalid_argument(name + " requires a nonnegative integer.");
    unsigned long value;
    try
    {
        value = std::stoul(text);
    }
    catch (const std::out_of_range&)
    {
        throw std::invalid_argument(name + " is out of range.");
    }
    if (value < minimum || value > maximum)
        throw std::invalid_argument(name + " is out of range.");
    return value;
}

int takeCount(Flags& flags, const std::string& name, int fallback)
{
    return static_cast<int>(takeInteger(flags, name, fallback, 1, std::numeric_limits<int>::max()));
}

double takeNumber(Flags& flags, const std::string& name, const std::string& fallback)
{
    const auto text = takeFlag(flags, name, fallback);
    char* end = nullptr;
    const double value = std::strtod(text.c_str(), &end);
    if (end == text.c_str() || end != text.c_str() + text.size() || !std::isfinite(value))
        throw std::invalid_argument(name + " requires a finite number.");
    return value;
}

void rejectUnknownFlags(const Flags& flags)
{
    if (!flags.empty())
        throw std::invalid_argument("Unknown option " + flags.begin()->first + ".");
}

struct ModelParameters
{
    std::string name;
    double rate;
    double volatility;
    double gamma;
    double kappa;
    double theta;

    std::shared_ptr<SDE> create() const
    {
        if (name == "gbm")
            return std::make_shared<GBM>(rate, volatility);
        if (name == "cev")
            return std::make_shared<CEV>(rate, volatility, gamma);
        return std::make_shared<CIR>(kappa, theta, volatility);
    }
};

std::unique_ptr<Payoff> makePayoff(const std::string& name, double strike, double barrier)
{
    if (name == "european-call")
        return std::unique_ptr<Payoff>(new EuropeanCall(strike));
    if (name == "european-put")
        return std::unique_ptr<Payoff>(new EuropeanPut(strike));
    if (name == "asian-call" || name == "asian-put")
        return std::unique_ptr<Payoff>(new AsianOption(strike, name == "asian-call"));

    for (const std::string direction : {"up", "down"})
        for (const std::string activation : {"in", "out"})
            for (const std::string kind : {"call", "put"})
                if (name == direction + "-and-" + activation + "-" + kind)
                    return std::unique_ptr<Payoff>(
                        new BarrierOption(strike, barrier, kind == "call", direction == "up", activation == "in"));

    throw std::invalid_argument("Unknown option contract '" + name + "'.");
}

template <class Scheme>
struct Stepper
{
    Scheme method;

    double operator()(double price, double time, double dt, double dW)
    {
        return method.advance(price, time, dt, dW);
    }
};

template <class Scheme>
mc::SimulationEstimate simulate(const mc::SimulationConfig& config, const Payoff& payoff,
                                const ModelParameters& model, std::uint32_t seed, int workers)
{
    const auto makeStep = [&model] { return Stepper<Scheme>{Scheme(model.create())}; };
    return mc::simulate(config, makeStep, payoff, seed, workers);
}

mc::SimulationEstimate priceWithScheme(const mc::SimulationConfig& config, const Payoff& payoff,
                                      const ModelParameters& model, const std::string& scheme,
                                      std::uint32_t seed, int workers)
{
    if (scheme == "euler")
        return simulate<EulerMethod>(config, payoff, model, seed, workers);
    if (scheme == "milstein")
        return simulate<MilsteinMethod>(config, payoff, model, seed, workers);
    if (scheme == "predictor-corrector")
        return simulate<DriftAdjustedPredictorCorrector>(config, payoff, model, seed, workers);
    if (scheme != "exact-gbm")
        throw std::invalid_argument("Unknown time-stepping scheme '" + scheme + "'.");
    if (model.name != "gbm")
        throw std::invalid_argument("exact-gbm requires --model gbm.");

    const GBM gbm(model.rate, model.volatility);
    const auto makeStep = [gbm] {
        return [gbm](double price, double, double dt, double dW) {
            return gbm.exactStep(price, dt, dW);
        };
    };
    return mc::simulate(config, makeStep, payoff, seed, workers);
}

void runPrice(Flags& flags, mc::SimulationConfig config, std::uint32_t seed)
{
    config.initialPrice = takeNumber(flags, "--spot", "100");
    config.maturity = takeNumber(flags, "--maturity", "1");
    const double strike = takeNumber(flags, "--strike", "100");
    const double barrier = takeNumber(flags, "--barrier", "110");
    const int workers = takeCount(flags, "--workers", 1);
    const auto option = takeFlag(flags, "--option", "european-call");
    const auto scheme = takeFlag(flags, "--scheme", "euler");
    const ModelParameters model{
        takeFlag(flags, "--model", "gbm"), takeNumber(flags, "--rate", "0.05"),
        takeNumber(flags, "--volatility", "0.2"), takeNumber(flags, "--gamma", "0.5"),
        takeNumber(flags, "--kappa", "0.1"), takeNumber(flags, "--theta", "0.2")
    };
    rejectUnknownFlags(flags);
    if (model.name != "gbm" && model.name != "cev" && model.name != "cir")
        throw std::invalid_argument("Unknown model '" + model.name + "'.");
    if (strike <= 0 || barrier <= 0)
        throw std::invalid_argument("Strike and barrier must be positive.");
    if (model.volatility < 0 || model.gamma < 0 || model.kappa < 0 || model.theta < 0)
        throw std::invalid_argument("Volatility, gamma, kappa, and theta must be nonnegative.");

    const auto payoff = makePayoff(option, strike, barrier);
    const auto start = Clock::now();
    const auto estimate = priceWithScheme(config, *payoff, model, scheme, seed, workers)
                              .discounted(model.rate, config.maturity);
    const auto seconds = std::chrono::duration<double>(Clock::now() - start).count();
    std::cout << "Option: " << option << '\n'
              << "Discounted price: " << estimate.value << '\n'
              << "Standard error: " << estimate.standardError << '\n'
              << "Elapsed seconds: " << seconds << '\n';
}

void benchmark(const char* name, const Payoff& payoff, const mc::SimulationConfig& config,
               std::uint32_t seed, int maxWorkers, int repeats)
{
    const ModelParameters model{"gbm", 0.05, 0.2, 0.5, 0.1, 0.2};
    mc::SimulationEstimate reference{};
    double serialTime = 0.0;

    std::cout << name << "\nworkers,median_seconds,paths_per_second,speedup,mean_payoff,standard_error\n";
    for (int workers = 1;; workers = workers > maxWorkers / 2 ? maxWorkers : workers * 2)
    {
        std::vector<double> durations;
        mc::SimulationEstimate result{};
        for (int repeat = 0; repeat < repeats; ++repeat)
        {
            const auto start = Clock::now();
            result = simulate<EulerMethod>(config, payoff, model, seed, workers);
            durations.push_back(std::chrono::duration<double>(Clock::now() - start).count());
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

void runBenchmark(Flags& flags, const mc::SimulationConfig& config, std::uint32_t seed)
{
    const int maxWorkers = takeCount(flags, "--max-workers", 4);
    const int repeats = takeCount(flags, "--repeats", 3);
    rejectUnknownFlags(flags);

    std::cout << config.paths << " paths, " << config.timeSteps << " steps, " << repeats << " runs\n";
    benchmark("European call", EuropeanCall(100.0), config, seed, maxWorkers, repeats);
    benchmark("Geometric Asian put", AsianOption(100.0, false), config, seed, maxWorkers, repeats);
}

} // namespace

int main(int argc, char* argv[])
{
    try
    {
        const std::string command = argc > 1 ? argv[1] : "--help";
        if ((command == "--help" && argc <= 2) ||
            ((command == "price" || command == "benchmark") && argc == 3 && std::string(argv[2]) == "--help"))
        {
            printUsage();
            return 0;
        }
        if (command != "price" && command != "benchmark")
            throw std::invalid_argument("Unknown command '" + command + "'.");

        auto flags = parseFlags(argc, argv);
        const mc::SimulationConfig config{100.0, 1.0, takeCount(flags, "--steps", 500),
                                          takeCount(flags, "--paths", 100000)};
        const auto seed = static_cast<std::uint32_t>(
            takeInteger(flags, "--seed", 12345, 0, std::numeric_limits<std::uint32_t>::max()));

        std::cout << std::setprecision(9);
        if (command == "price")
            runPrice(flags, config, seed);
        else
            runBenchmark(flags, config, seed);
    }
    catch (const std::exception& error)
    {
        std::cerr << "mc: " << error.what() << "\nRun mc --help for usage.\n";
        return 1;
    }
}
