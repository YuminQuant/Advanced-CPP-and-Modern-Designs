/*
 * File: MCSolver.cpp
 * Author: Yumin Wu
 * Date: 01/13/2025
 *
 * Description:
 * This file implements the MCSolver class, which performs Monte Carlo simulations to solve stochastic differential equations (SDEs)
 * and compute option prices. The solver uses numerical methods (FDM) to advance the solution of the SDE, random number generation (RNG)
 * to simulate Wiener process increments, and payoff functions to calculate the option value based on the simulated price paths.
 * The class supports both standard options (e.g., European options) and path-dependent options (e.g., Asian options).
 */

#include "MCSolver.hpp"
#include "MonteCarlo.hpp"

MCSolver::MCSolver(const std::tuple<std::shared_ptr<SDE>, std::shared_ptr<FDM>, std::shared_ptr<RNG>, std::shared_ptr<Payoff>, double, double, int, int>& config)
    : sde(std::get<0>(config)), // Initialize SDE
    fdm(std::get<1>(config)), // Initialize FDM
    rng(std::get<2>(config)), // Initialize RNG
    payoff(std::get<3>(config)), // Initialize Payoff
    S0(std::get<4>(config)), // Initial stock price
    T(std::get<5>(config)), // Maturity
    N(std::get<6>(config)), // Number of time steps
    M(std::get<7>(config)) // Number of simulations
{
    // Validate input parameters
    if (!sde || !fdm || !rng || !payoff)
    {
        throw std::invalid_argument("One or more components (SDE, FDM, RNG, Payoff) are null.");
    }
    mc::detail::validate({S0, T, N, M});
}

double MCSolver::solve()
{
    auto step = [this](double price, double time, double dt, double dW) {
        return fdm->advance(price, time, dt, dW);
    };
    auto nextNormal = [this] { return rng->generate(); };
    return mc::detail::samplePayoffs({S0, T, N, M}, M, step, nextNormal, *payoff).estimate().value;
}
