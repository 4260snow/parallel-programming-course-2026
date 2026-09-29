#include "benchmark.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <latch>
#include <random>
#include <thread>

std::vector<uint64_t> generate(uint64_t count, uint64_t seed)
{
    constexpr int maxValue = 1023;
    constexpr double exp = 1.15;

    std::vector<double> weights(maxValue);
    for (int k = 1; k <= maxValue; ++k)
    {
        weights[k - 1] = 1.0 / std::pow(static_cast<double>(k), exp);
    }

    std::mt19937_64 generator(seed);
    std::discrete_distribution<int> distribution(weights.begin(), weights.end());

    std::vector<uint64_t> values;
    values.reserve(count);

    for (uint64_t i = 0; i < count; ++i)
    {
        values.push_back(static_cast<uint64_t>(distribution(generator) + 1));
    }

    return values;
}

/*
double run(MetricsCollector &collector, std::vector<uint64_t> &values,
           int thread_count, int seconds)
{
    std::latch start_latch(1);
    std::atomic<bool> stop{false};
    std::vector<uint64_t> operations(thread_count, 0);
    std::vector<std::thread> threads;
    threads.reserve(thread_count);

    for (int k = 0; k < thread_count; ++k)
    {
        threads.emplace_back([&, k]
                             {
      uint64_t local_count = 0;
      size_t index = static_cast<size_t>(k) * 1000 % values.size();

      start_latch.wait();

      while (!stop.load(std::memory_order_relaxed)) {
        collector.record(values[index]);
        ++local_count;

        ++index;
        if (index == values.size()) {
          index = 0;
        }
      }

      operations[k] = local_count; });
    }

    start_latch.count_down();

    const auto start = std::chrono::steady_clock::now();

    std::this_thread::sleep_for(std::chrono::seconds(seconds));

    stop.store(true, std::memory_order_relaxed);

    for (auto &thread : threads)
    {
        thread.join();
    }

    const auto finish = std::chrono::steady_clock::now();
    const std::chrono::duration<double> elapsed = finish - start;

    uint64_t total_operations = 0;
    for (uint64_t count : operations)
    {
        total_operations += count;
    }

    return static_cast<double>(total_operations) / elapsed.count();
}
*/
double run(MetricsCollector &collector, std::vector<uint64_t> &values,
           int thread_count, int seconds)
{
    std::latch start_latch(1);
    std::atomic<bool> stop{false};
    std::vector<uint64_t> operations(thread_count, 0);
    std::vector<std::thread> threads;
    threads.reserve(thread_count);

    for (int k = 0; k < thread_count; ++k)
    {
        threads.emplace_back([&, k]
                             {
            uint64_t local_count = 0;
            size_t index = static_cast<size_t>(k) * 1000 % values.size();

            start_latch.wait();

            while (!stop.load(std::memory_order_relaxed))
            {
                collector.record(values[index]);
                ++local_count;

                ++index;
                if (index == values.size())
                {
                    index = 0;
                }
            }

            operations[k] = local_count;
        });
    }

    const auto start = std::chrono::steady_clock::now();
    start_latch.count_down();

    std::this_thread::sleep_for(std::chrono::seconds(seconds));

    stop.store(true, std::memory_order_relaxed);
    const auto finish = std::chrono::steady_clock::now();

    for (auto &thread : threads)
    {
        thread.join();
    }

    const std::chrono::duration<double> elapsed = finish - start;

    uint64_t total_operations = 0;
    for (uint64_t count : operations)
    {
        total_operations += count;
    }

    return static_cast<double>(total_operations) / elapsed.count();
}

double median(std::vector<double> values)
{
    std::sort(values.begin(), values.end());

    const size_t middle = values.size() / 2;

    if (values.size() % 2 == 0)
    {
        return (values[middle - 1] + values[middle]) / 2.0;
    }

    return values[middle];
}
