// Standalone variance-reduction study using the library's GBM, RNG and call.
#include "MonteCarlo.hpp"
#include "SDE.hpp"
#include <chrono>
#include <fstream>
#include <iomanip>

namespace {
using Clock = std::chrono::steady_clock;
using Moments = mc::detail::PayoffMoments;
constexpr int budget = 100000, pilotBudget = 8192, repetitions = 96;
constexpr double S = 100, K = 100, r = .05, vol = .2, T = 1;
const double df = std::exp(-r*T);
const GBM model(r,vol);
const EuropeanCall call(K);
const char* names[] = {"plain","antithetic","control","combined"};

double phi(double x) { return .5 * std::erfc(-x/std::sqrt(2.)); }

double blackScholes() {
    const double d1 = (std::log(S/K) + (r+.5*vol*vol)*T)/(vol*std::sqrt(T));
    return S*phi(d1) - K*df*phi(d1-vol*std::sqrt(T));
}

struct Sample {
    double x, y;
};

Sample sample(MersenneTwister& normal, bool paired) {
    double dW = std::sqrt(T)*normal();
    double a = model.exactStep(S,T,dW);
    if (!paired) return {df*a - S, df*call(a)};
    double b = model.exactStep(S,T,-dW);
    return {df*(a+b)/2-S, df*(call(a)+call(b))/2};
}

// Least squares with intercept. X already has zero population mean.
double fit(std::uint32_t seed, bool paired) {
    std::seed_seq pilotSeed{seed, 1u};
    MersenneTwister normal(pilotSeed);
    int n = pilotBudget/(paired ? 2 : 1);
    double x = 0, y = 0, xx = 0, xy = 0;
    for (int i=0; i<n; ++i) {
        Sample row = sample(normal, paired);
        x += row.x;
        y += row.y;
        xx += row.x*row.x;
        xy += row.x*row.y;
    }
    return (xy-x*y/n)/(xx-x*x/n);
}

struct Result {
    int pilot, units;
    double beta, price, se, ms;
};

Result run(int method, std::uint32_t seed) {
    auto start = Clock::now();
    const bool paired = method%2 != 0;
    const bool control = method>=2;
    int pilot = control ? pilotBudget : 0;
    double beta = control ? fit(seed,paired) : 0;
    std::seed_seq mainSeed{seed, 0u};
    MersenneTwister normal(mainSeed);
    int units = (budget-pilot)/(paired ? 2 : 1);
    Moments values;
    for (int i=0; i<units; ++i) {
        Sample row = sample(normal,paired);
        values.add(row.y - beta*row.x);
    }
    auto result = values.estimate();
    double ms = std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    return {pilot, units, beta, result.value, result.standardError, ms};
}
} // namespace

int main() {
    std::ofstream raw("runs.csv"), summary("summary.csv");
    raw.exceptions(std::ios::badbit | std::ios::failbit);
    summary.exceptions(std::ios::badbit | std::ios::failbit);
    raw << std::setprecision(15)
        << "seed,order,method,transitions,pilot_transitions,main_units,beta,price,se,reference,ms\n";
    summary << std::setprecision(15)
        << "method,seeds,mean,rmse,variance,variance_reduction,median_ms,efficiency_ratio\n";
    const double ref = blackScholes();
    Moments means[4], mse[4];
    std::vector<double> ms[4];
    for (int method=0; method<4; ++method) run(method,1u); // Warm up.
    for (int rep=0; rep<repetitions; ++rep) {
        std::uint32_t seed = 25001u+rep;
        for (int order=0; order<4; ++order) {
            int method = (rep+order)%4;
            auto result = run(method,seed);
            raw << seed << ',' << order+1 << ',' << names[method] << ',' << budget
                << ',' << result.pilot << ',' << result.units << ',' << result.beta
                << ',' << result.price << ',' << result.se << ',' << ref << ',' << result.ms << '\n';
            double error = result.price - ref;
            mse[method].add(error*error);
            means[method].add(result.price);
            ms[method].push_back(result.ms);
        }
    }
    double baseMs = 0.;
    for (int method=0; method<4; ++method) {
        auto& times = ms[method];
        std::sort(times.begin(),times.end());
        double median = .5*(times[repetitions/2-1] + times[repetitions/2]);
        if (method==0) baseMs = median;
        double vr = means[0].squaredDeviation/means[method].squaredDeviation;
        summary << names[method] << ',' << repetitions << ',' << means[method].mean
                << ',' << std::sqrt(mse[method].mean) << ',' << means[method].squaredDeviation/(repetitions-1)
                << ',' << vr << ',' << median << ',' << vr*baseMs/median << '\n';
    }
}
