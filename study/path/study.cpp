// Discrete monitoring with common paths. Link against the original mc_pricing library.
#include "MonteCarlo.hpp"
#include "SDE.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>

namespace {
constexpr int grid = 500, batchSize = 4096, paths = 200000;
constexpr double spot = 100, strike = 100, rate = .05, sigma = .20, maturity = 1;
constexpr std::uint32_t seed = 12345;
const int steps[] = {1, 2, 4, 20, 100, grid};
const int frequencies = sizeof(steps)/sizeof(steps[0]);
const int levels = 13;
using Moments = mc::detail::PayoffMoments;
const double discount = std::exp(-rate * maturity);

double cdf(double x) { return .5 * std::erfc(-x / std::sqrt(2.)); }

// log geometric mean for observations at iT/m, i = 0, ..., m
double asianReference(int m) {
    const double mean = std::log(spot) + .5 * (rate - sigma*sigma/2.) * maturity;
    const double var = sigma*sigma * maturity * (2.*m + 1.) / (6.*(m + 1.));
    const double d2 = (mean - std::log(strike))/std::sqrt(var);
    const double d1 = d2 + std::sqrt(var);
    return discount * (strike*cdf(-d2) - std::exp(mean + var/2.)*cdf(-d1));
}

struct Stats {
    Moments hit, in, out, loss;
    double parity = 0;
};

void savePath(int id, const std::vector<double>& path) {
    std::ofstream f("example.csv");
    f.exceptions(std::ios::badbit | std::ios::failbit);
    f << std::setprecision(15) << "path_id,step,time,spot,quarterly,geometric_mean\n";
    double logSum = 0;
    for (double s : path) logSum += std::log(s);
    const double g = std::exp(logSum / path.size());
    for (int i=0; i<=grid; ++i) {
        f << id << ',' << i << ',' << maturity*i/grid << ',' << path[i] << ','
          << (i % (grid/4) == 0) << ',' << g << '\n';
    }
}

void writeAsian(std::ostream& f, const Moments& values) {
    auto mc = values.estimate().discounted(rate, maturity);
    double ref = asianReference(grid);
    f << values.count << ',' << grid << ',' << mc.value << ',' << mc.standardError
      << ',' << ref << ',' << (mc.value-ref)/mc.standardError << '\n';
}
} // namespace

int main() {
    std::ofstream asian("asian.csv"), barrier("barrier.csv");
    asian.exceptions(std::ios::badbit | std::ios::failbit);
    barrier.exceptions(std::ios::badbit | std::ios::failbit);
    asian << std::setprecision(15) << "paths,steps,price,se,reference,z_score\n";
    barrier << std::setprecision(15)
            << "steps,barrier,hit_rate,in_call,in_se,out_call,out_se,european_call,"
               "european_se,parity_max_abs,loss_vs_quarterly,loss_se\n";
    GBM model(rate, sigma);
    EuropeanCall call(strike);
    AsianOption asianPut(strike, false);
    Stats stats[frequencies][levels];
    Moments calls, puts;
    bool exampleSaved = false;
    std::vector<double> path(grid+1, spot);
    std::vector<double> sub[frequencies];
    for (int j=0; j<frequencies; ++j) sub[j].resize(steps[j]+1);
    double dt = maturity/grid;
    for (int begin=0; begin<paths; begin+=batchSize) {
        std::seed_seq stream{seed, static_cast<std::uint32_t>(begin/batchSize)};
        MersenneTwister normal(stream);
        for (int p=begin; p<std::min(begin+batchSize,paths); ++p) {
            for (int i=1; i<=grid; ++i)
                path[i] = model.exactStep(path[i-1],dt,std::sqrt(dt)*normal());
            double vanilla = call(path);
            calls.add(vanilla);
            puts.add(asianPut(path));
            if (p+1 == 100000 || p+1 == paths) writeAsian(asian,puts);
            // Copy only actual observations, never resimulate the coarser path.
            double maxima[frequencies];
            for (int j=0; j<frequencies; ++j) {
                for (int i=0; i<=steps[j]; ++i) sub[j][i] = path[i*(grid/steps[j])];
                maxima[j] = *std::max_element(sub[j].begin(),sub[j].end());
                if (j && maxima[j] < maxima[j-1]) throw std::logic_error("Grid mismatch");
            }
            // Select an illustrative missed crossing, separately from the price estimates.
            if (!exampleSaved && maxima[2] <= 116 && maxima[frequencies-1] >= 122
                && path.back() > 103) {
                savePath(p+1,path);
                exampleSaved = true;
            }
            for (int k=0; k<levels; ++k) {
                double b = 100+5*k;
                BarrierOption upIn(strike,b,true,true,true), upOut(strike,b,true,true,false);
                double quarterly = upOut(sub[2]);
                for (int j=0; j<frequencies; ++j) {
                    auto& s = stats[j][k];
                    double in = upIn(sub[j]), out = upOut(sub[j]);
                    if (in != (maxima[j] >= b ? vanilla : 0.) || in+out != vanilla)
                        throw std::logic_error("Barrier payoff mismatch");
                    s.hit.add(maxima[j] >= b);
                    s.in.add(in);
                    s.out.add(out);
                    s.loss.add(quarterly - out);
                    s.parity = std::max(s.parity,std::abs(in + out - vanilla));
                }
            }
        }
    }
    if (!exampleSaved) throw std::logic_error("No qualifying example");
    auto vanilla = calls.estimate().discounted(rate,maturity);
    for (int j=0; j<frequencies; ++j) {
        for (int k=0; k<levels; ++k) {
            auto& s = stats[j][k];
            auto in = s.in.estimate().discounted(rate,maturity);
            auto out = s.out.estimate().discounted(rate,maturity);
            auto loss = s.loss.estimate().discounted(rate,maturity);
            barrier << steps[j] << ',' << (100+5*k) << ',' << s.hit.mean
                    << ',' << in.value << ',' << in.standardError
                    << ',' << out.value << ',' << out.standardError
                    << ',' << vanilla.value << ',' << vanilla.standardError
                    << ',' << s.parity << ',' << loss.value << ',' << loss.standardError << '\n';
        }
    }
}
