// Coupled GBM discretization study. Link against the unchanged C++ pricing library.
#include "FDM.hpp"
#include "Payoff.hpp"
#include "RNG.hpp"
#include <array>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {
constexpr int paths = 262144, block = 256, levels = 9, finest = 1024;
constexpr unsigned seed = 12345;
constexpr double spot = 100., strike = 100., rate = 0.05, sigma = 0.20, maturity = 1.;
constexpr int exact = 3, methods = 4;
static_assert(paths % block == 0, "whole blocks required");
const char *names[] = {"euler", "milstein", "predictor-corrector", "exact-gbm"};
using Terminal = std::array<double,block>;
using Clock = std::chrono::steady_clock;

struct Stats {
    int n = 0;
    double squaredError = 0., value = 0., meanDiff = 0., m2 = 0., seconds = 0.;
    void add(double terminalError, double call, double referenceCall) {
        ++n;
        squaredError += terminalError * terminalError;
        value += call;
        const double diff = call - referenceCall;
        const double delta = diff - meanDiff;
        meanDiff += delta / n;
        m2 += delta * (diff - meanDiff);
    }
    void write(const char *method, int steps) const {
        if (n != paths) throw std::logic_error("Incomplete sample");
        std::cout << method << ',' << steps << ',' << n << ',' << seed << ','
                  << std::sqrt(squaredError/n) << ',' << value/n << ',' << meanDiff << ','
                  << std::sqrt(m2/(n-1)/n) << ',' << seconds << '\n';
    }
};

template<class Step>
double advance(const std::vector<double>& dW, int steps, Terminal& out, Step step) {
    const double dt = maturity/steps;
    const auto start = Clock::now();
    for (int i=0; i<block; ++i) {
        double s = spot;
        for (int j=0; j<steps; ++j)
            s = step(s, j*dt, dt, dW[i*steps+j]);
        out[i] = s;
    }
    return std::chrono::duration<double>(Clock::now()-start).count();
}
} // namespace

int main() {
    const auto model = std::make_shared<GBM>(rate,sigma);
    EulerMethod euler(model);
    MilsteinMethod milstein(model);
    DriftAdjustedPredictorCorrector corrector(model);
    EuropeanCall call(strike);
    MersenneTwister normal(seed);
    const double discount = std::exp(-rate*maturity);
    std::vector<double> dW(block*finest);
    Terminal terminal[methods];
    Stats summary[levels][methods];
    for (int b=0; b<paths/block; ++b) {
        for (double& x : dW) x = std::sqrt(maturity/finest)*normal();
        for (int level=0; level<levels; ++level) {
            const int steps = finest >> level;
            // Rotate method order so each sees the same number of first passes.
            for (int offset=0; offset<methods; ++offset) {
                const int k = (b+offset)%methods;
                auto& out = terminal[k];
                auto& elapsed = summary[level][k].seconds;
                if (k == exact)
                    elapsed += advance(dW,steps,out,[&](double s,double,double dt,double dw){
                        return model->exactStep(s,dt,dw);
                    });
                else if (k == 0)
                    elapsed += advance(dW,steps,out,[&](double s,double t,double dt,double dw){
                        return euler.advance(s,t,dt,dw);
                    });
                else if (k == 1)
                    elapsed += advance(dW,steps,out,[&](double s,double t,double dt,double dw){
                        return milstein.advance(s,t,dt,dw);
                    });
                else
                    elapsed += advance(dW,steps,out,[&](double s,double t,double dt,double dw){
                        return corrector.advance(s,t,dt,dw);
                    });
            }
            for (int i=0; i<block; ++i) {
                double reference = terminal[exact][i];
                for (int k=0; k<methods; ++k) {
                    const double s = terminal[k][i];
                    if (!std::isfinite(s) || s < 0) throw std::runtime_error("Invalid terminal");
                    summary[level][k].add(s-reference, discount*call(s), discount*call(reference));
                }
            }
            // Each coarse interval consists of two adjacent fine intervals in the same path.
            if (level+1 < levels)
                for (int j=0; j<block*steps/2; ++j)
                    dW[j] = dW[2*j] + dW[2*j+1];
        }
    }
    std::cout << "scheme,steps,paths,seed,terminal_rmse,call_price,call_bias,paired_se,seconds\n"
              << std::setprecision(13);
    for (int level=levels-1; level>=0; --level)
        for (int k=0; k<methods; ++k)
            summary[level][k].write(names[k],finest >> level);
}
