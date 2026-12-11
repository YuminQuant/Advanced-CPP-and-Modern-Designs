#ifndef PARALLEL_FOR_HPP
#define PARALLEL_FOR_HPP

#include <algorithm>
#include <cstddef>
#include <future>
#include <stdexcept>
#include <vector>

namespace mc {
namespace detail {

template <class Task>
void parallelFor(std::size_t count, std::size_t workers, const Task& task)
{
    if (workers == 0)
        throw std::invalid_argument("Worker count must be positive.");

    workers = std::min(workers, count);
    if (workers <= 1)
    {
        for (std::size_t index = 0; index < count; ++index)
            task(index);
        return;
    }

    auto runWorker = [&](std::size_t worker) {
        for (std::size_t index = worker; index < count; index += workers)
            task(index);
    };

    std::vector<std::future<void>> jobs;
    jobs.reserve(workers - 1);
    for (std::size_t worker = 1; worker < workers; ++worker)
        jobs.push_back(std::async(std::launch::async, runWorker, worker));

    runWorker(0);
    for (auto& job : jobs)
        job.get();
}

} // namespace detail
} // namespace mc

#endif
