// Standalone adapter for the same mc::simulate and stepper as the price CLI.
#include "MonteCarlo.hpp"
#include "FDM.hpp"
#include "SDE.hpp"
#include <chrono>
#include <iostream>
#include <iomanip>
#include <sys/resource.h>

using Timer=std::chrono::steady_clock;
double since(Timer::time_point t) { return std::chrono::duration<double>(Timer::now()-t).count(); }

struct Step {
    EulerMethod method{std::make_shared<GBM>(.05,.2)};
    double operator()(double s,double t,double h,double dw) {return method.advance(s,t,h,dw);}
};

int main(int argc,char** argv) {
    if(argc!=4) return 1;
    int workers=std::stoi(argv[1]), size=std::stoi(argv[2]);
    EuropeanCall euro(100);
    AsianOption asian(100,false);
    const Payoff& payoff=std::string(argv[3])=="call"?static_cast<const Payoff&>(euro):asian;
    const mc::SimulationConfig cfg{100,1,500,100000};
    const auto start=Timer::now();
    auto result=mc::simulate(cfg,[]{return Step{};},payoff,12345,workers,size).discounted(.05,1);
    double seconds=since(start);
    rusage usage{};
    getrusage(RUSAGE_SELF,&usage);
    std::cout<<std::setprecision(17)<<seconds<<","<<result.value<<","<<result.standardError<<","<<usage.ru_maxrss<<"\n";
}
