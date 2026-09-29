#include "base_collector.hpp"
#include "benchmark.hpp"
#include "empty_mutex_collector.hpp"
#include "mutex_collector.hpp"
#include "striped_collector.hpp"
#include "thread_local_collector.hpp"
#include "double_buffer_collector.hpp"

#include <cstdint>
#include <iomanip>
#include <iostream>
#include <thread>
#include <vector>


void stage_0()
{
  constexpr uint64_t kValueCount = 1ULL << 20;
  constexpr uint64_t kSeed = 42;
  constexpr int kThreads = 1;
  constexpr int kWarmupSeconds = 5;
  constexpr int kMeasurementSeconds = 5;
  constexpr int kRuns = 5;

  std::vector<uint64_t> values = generate(kValueCount, kSeed);

  std::cout << "Stage 0: BaseMetricsCollector\n";
  std::cout << "Threads: " << kThreads << '\n';
  std::cout << "Warmup: " << kWarmupSeconds << " s\n";
  std::cout << "Runs: " << kRuns << " x " << kMeasurementSeconds << " s\n\n";

  {
    BaseMetricsCollector collector;
    run(collector, values, kThreads, kWarmupSeconds);
  }

  std::vector<double> results;
  results.reserve(kRuns);

  for (int i = 0; i < kRuns; ++i)
  {
    BaseMetricsCollector collector;

    const double throughput = run(collector, values, kThreads, kMeasurementSeconds);

    results.push_back(throughput);

    const Snapshot snapshot = collector.snapshot();

    std::cout << "Run " << (i + 1) << ": "
              << std::fixed << std::setprecision(2)
              << throughput << " op/s"
              << ", count=" << snapshot.count << '\n';
  }

  const double baseline = median(results);

  std::cout << "\nBaseline T=1: "
            << std::fixed << std::setprecision(2)
            << baseline << " op/s\n";
}

void stage_1_1()
{
  constexpr uint64_t kValueCount = 1ULL << 20;
  constexpr uint64_t kSeed = 42;
  constexpr int kWarmupSeconds = 5;
  constexpr int kMeasurementSeconds = 5;
  constexpr int kRuns = 5;

  std::vector<int> thread_counts = {1, 2, 4, 8, 12};
  std::vector<uint64_t> values = generate(kValueCount, kSeed);

  std::cout << "Stage 1: MutexMetricsCollector\n";
  std::cout << "Warmup: " << kWarmupSeconds << " s\n";
  std::cout << "Runs: " << kRuns << " x " << kMeasurementSeconds << " s\n\n";

  for (int threads : thread_counts)
  {
    MutexMetricsCollector collector;

    run(collector, values, threads, kWarmupSeconds);

    std::vector<double> results;
    results.reserve(kRuns);

    for (int i = 0; i < kRuns; ++i)
    {
      const double throughput =
          run(collector, values, threads, kMeasurementSeconds);

      results.push_back(throughput);
    }

    const double throughput = median(results);
    const Snapshot snapshot = collector.snapshot();

    std::cout << "T=" << threads << ": "
              << std::fixed << std::setprecision(2)
              << throughput << " op/s"
              << ", count=" << snapshot.count << '\n';
  }
}

void stage_1_2()
{
  constexpr uint64_t kValueCount = 1ULL << 20;
  constexpr uint64_t kSeed = 42;
  constexpr int kWarmupSeconds = 5;
  constexpr int kMeasurementSeconds = 5;
  constexpr int kRuns = 5;

  std::vector<int> thread_counts = {1, 2, 4, 8, 12};
  std::vector<uint64_t> values = generate(kValueCount, kSeed);

  std::cout << "Stage 1: EmptyMutexCollector\n";
  std::cout << "Warmup: " << kWarmupSeconds << " s\n";
  std::cout << "Runs: " << kRuns << " x " << kMeasurementSeconds << " s\n\n";

  for (int threads : thread_counts)
  {
    EmptyMutexMetricsCollector collector;

    run(collector, values, threads, kWarmupSeconds);

    std::vector<double> results;
    results.reserve(kRuns);

    for (int i = 0; i < kRuns; ++i)
    {
      results.push_back(
          run(collector, values, threads, kMeasurementSeconds));
    }

    const double throughput = median(results);

    std::cout << "T=" << threads << ": "
              << std::fixed << std::setprecision(2)
              << throughput << " op/s\n";
  }
}

void stage_2_1()
{
  constexpr uint64_t kValueCount = 1ULL << 20;
  constexpr uint64_t kSeed = 42;
  constexpr int kWarmupSeconds = 5;
  constexpr int kMeasurementSeconds = 5;
  constexpr int kRuns = 5;

  std::vector<int> thread_counts = {1, 2, 4, 8, 12};
  std::vector<uint64_t> values = generate(kValueCount, kSeed);

  std::cout << "Stage 2: StripedMetricsCollector\n";
  std::cout << "Stripes: 16\n";
  std::cout << "Warmup: " << kWarmupSeconds << " s\n";
  std::cout << "Runs: " << kRuns << " x "
            << kMeasurementSeconds << " s\n\n";

  for (int threads : thread_counts)
  {
    StripedMetricsCollector collector;

    run(collector, values, threads, kWarmupSeconds);

    std::vector<double> results;
    results.reserve(kRuns);

    for (int i = 0; i < kRuns; ++i)
    {
      results.push_back(
          run(collector, values, threads, kMeasurementSeconds));
    }

    const double throughput = median(results);
    const Snapshot snapshot = collector.snapshot();

    std::cout << "T=" << threads << ": "
              << std::fixed << std::setprecision(2)
              << throughput << " op/s"
              << ", count=" << snapshot.count << '\n';
  }
}

void stage_2_test()
{
  constexpr int kWriterCount = 4;
  constexpr int kSnapshotCount = 10'000;

  StripedMetricsCollector collector;

  std::atomic<bool> stop{false};
  std::vector<uint64_t> operations(kWriterCount, 0);
  std::vector<std::thread> writers;
  writers.reserve(kWriterCount);

  for (int i = 0; i < kWriterCount; ++i)
  {
    writers.emplace_back([&, i]
                         {
      uint64_t local_count = 0;

      while (!stop.load(std::memory_order_relaxed)) {
        collector.record(1);
        ++local_count;
      }

      operations[i] = local_count; });
  }

  uint64_t broken_snapshots = 0;
  uint64_t sum_less_than_count = 0;
  uint64_t sum_greater_than_count = 0;

  for (int i = 0; i < kSnapshotCount; ++i)
  {
    const Snapshot snapshot = collector.snapshot();

    uint64_t bucket_sum = 0;
    for (uint64_t bucket : snapshot.buckets)
    {
      bucket_sum += bucket;
    }

    if (bucket_sum != snapshot.count)
    {
      ++broken_snapshots;

      if (bucket_sum < snapshot.count)
      {
        ++sum_less_than_count;
      }
      else
      {
        ++sum_greater_than_count;
      }
    }
  }

  stop.store(true, std::memory_order_relaxed);

  for (auto &writer : writers)
  {
    writer.join();
  }

  uint64_t total_operations = 0;
  for (uint64_t count : operations)
  {
    total_operations += count;
  }

  const Snapshot final_snapshot = collector.snapshot();

  const double broken_percent =
      100.0 * static_cast<double>(broken_snapshots) /
      static_cast<double>(kSnapshotCount);

  uint64_t final_bucket_sum = 0;
  for (uint64_t bucket : final_snapshot.buckets)
  {
    final_bucket_sum += bucket;
  }

  std::cout << "Inconsistency Test\n";
  std::cout << "Writers: " << kWriterCount << '\n';
  std::cout << "Snapshots: " << kSnapshotCount << '\n';
  std::cout << "Broken snapshots: " << broken_snapshots
            << " (" << broken_percent << "%)\n";
  std::cout << "Sum < count: " << sum_less_than_count << '\n';
  std::cout << "Sum > count: " << sum_greater_than_count << '\n';
  std::cout << '\n';

  std::cout << "Writer operations: " << total_operations << '\n';
  std::cout << "Final count: " << final_snapshot.count << '\n';
  std::cout << "Final bucket sum: " << final_bucket_sum << '\n';
}

void stage_3_1()
{
    constexpr uint64_t kValueCount = 1ULL << 20;
    constexpr uint64_t kSeed = 42;
    constexpr int kWarmupSeconds = 5;
    constexpr int kMeasurementSeconds = 5;
    constexpr int kRuns = 5;

    std::vector<int> thread_counts = {1, 2, 4, 8, 12};
    std::vector<uint64_t> values = generate(kValueCount, kSeed);

    std::cout << "Stage 3: ThreadLocalCollector\n";
    std::cout << "Warmup: " << kWarmupSeconds << " s\n";
    std::cout << "Runs: " << kRuns << " x "
              << kMeasurementSeconds << " s\n\n";

    for (int threads : thread_counts)
    {
        ThreadLocalCollector collector;

        run(collector, values, threads, kWarmupSeconds);

        std::vector<double> results;
        results.reserve(kRuns);

        for (int i = 0; i < kRuns; ++i)
        {
            results.push_back(
                run(collector, values, threads, kMeasurementSeconds));
        }

        const double throughput = median(results);
        const Snapshot snapshot = collector.snapshot();

        std::cout << "T=" << threads << ": "
                  << std::fixed << std::setprecision(2)
                  << throughput << " op/s"
                  << ", count=" << snapshot.count << '\n';
    }
}

void stage_3_test()
{
    constexpr int kWriterCount = 4;
    constexpr int kSnapshotCount = 10'000;

    ThreadLocalCollector collector;

    std::atomic<bool> stop{false};
    std::vector<uint64_t> operations(kWriterCount, 0);
    std::vector<std::thread> writers;
    writers.reserve(kWriterCount);

    for (int i = 0; i < kWriterCount; ++i)
    {
        writers.emplace_back([&, i]
                             {
      uint64_t local_count = 0;

      while (!stop.load(std::memory_order_relaxed))
      {
        collector.record(1);
        ++local_count;
      }

      operations[i] = local_count; });
    }

    uint64_t broken_snapshots = 0;
    uint64_t sum_less_than_count = 0;
    uint64_t sum_greater_than_count = 0;

    for (int i = 0; i < kSnapshotCount; ++i)
    {
        const Snapshot snapshot = collector.snapshot();

        uint64_t bucket_sum = 0;
        for (uint64_t bucket : snapshot.buckets)
        {
            bucket_sum += bucket;
        }

        if (bucket_sum != snapshot.count)
        {
            ++broken_snapshots;

            if (bucket_sum < snapshot.count)
            {
                ++sum_less_than_count;
            }
            else
            {
                ++sum_greater_than_count;
            }
        }
    }

    stop.store(true, std::memory_order_relaxed);

    for (auto &writer : writers)
    {
        writer.join();
    }

    uint64_t total_operations = 0;
    for (uint64_t count : operations)
    {
        total_operations += count;
    }

    const Snapshot final_snapshot = collector.snapshot();

    const double broken_percent =
        100.0 * static_cast<double>(broken_snapshots) /
        static_cast<double>(kSnapshotCount);

    uint64_t final_bucket_sum = 0;
    for (uint64_t bucket : final_snapshot.buckets)
    {
        final_bucket_sum += bucket;
    }

    std::cout << "Inconsistency Test\n";
    std::cout << "Writers: " << kWriterCount << '\n';
    std::cout << "Snapshots: " << kSnapshotCount << '\n';
    std::cout << "Broken snapshots: " << broken_snapshots
              << " (" << broken_percent << "%)\n";
    std::cout << "Sum < count: " << sum_less_than_count << '\n';
    std::cout << "Sum > count: " << sum_greater_than_count << '\n';
    std::cout << '\n';

    std::cout << "Writer operations: " << total_operations << '\n';
    std::cout << "Final count: " << final_snapshot.count << '\n';
    std::cout << "Final bucket sum: " << final_bucket_sum << '\n';
}

void stage_4_1()
{
    constexpr uint64_t kValueCount = 1ULL << 20;
    constexpr uint64_t kSeed = 42;
    constexpr int kWarmupSeconds = 5;
    constexpr int kMeasurementSeconds = 5;
    constexpr int kRuns = 5;

    std::vector<int> thread_counts = {1, 2, 4, 8, 12};
    std::vector<uint64_t> values = generate(kValueCount, kSeed);

    std::cout << "Stage 4: DoubleBufferCollector\n";
    std::cout << "Warmup: " << kWarmupSeconds << " s\n";
    std::cout << "Runs: " << kRuns << " x "
              << kMeasurementSeconds << " s\n\n";

    for (int threads : thread_counts)
    {
        DoubleBufferCollector collector;

        run(collector, values, threads, kWarmupSeconds);

        std::vector<double> results;
        results.reserve(kRuns);

        for (int i = 0; i < kRuns; ++i)
        {
            results.push_back(run(collector, values, threads, kMeasurementSeconds));
        }

        const double throughput = median(results);
        const Snapshot snapshot = collector.snapshot();

        std::cout << "T=" << threads << ": "
                  << std::fixed << std::setprecision(2)
                  << throughput << " op/s"
                  << ", count=" << snapshot.count << '\n';
    }
}

void stage_4_test()
{
    constexpr int kWriterCount = 4;
    constexpr int kSnapshotCount = 10'000;

    DoubleBufferCollector collector;

    std::atomic<bool> stop{false};
    std::vector<uint64_t> operations(kWriterCount, 0);
    std::vector<std::thread> writers;
    writers.reserve(kWriterCount);

    for (int i = 0; i < kWriterCount; ++i)
    {
        writers.emplace_back([&, i]
                             {
      uint64_t local_count = 0;

      while (!stop.load(std::memory_order_relaxed))
      {
        collector.record(1);
        ++local_count;
      }

      operations[i] = local_count; });
    }

    uint64_t broken_snapshots = 0;
    uint64_t sum_less_than_count = 0;
    uint64_t sum_greater_than_count = 0;

    for (int i = 0; i < kSnapshotCount; ++i)
    {
        const Snapshot snapshot = collector.snapshot();

        uint64_t bucket_sum = 0;

        for (uint64_t bucket : snapshot.buckets)
        {
            bucket_sum += bucket;
        }

        if (bucket_sum != snapshot.count)
        {
            ++broken_snapshots;

            if (bucket_sum < snapshot.count)
            {
                ++sum_less_than_count;
            }
            else
            {
                ++sum_greater_than_count;
            }
        }
    }

    stop.store(true, std::memory_order_relaxed);

    for (auto &writer : writers)
    {
        writer.join();
    }

    uint64_t total_operations = 0;

    for (uint64_t count : operations)
    {
        total_operations += count;
    }

    const Snapshot final_snapshot = collector.snapshot();

    const double broken_percent = 100.0 * static_cast<double>(broken_snapshots) /
                                  static_cast<double>(kSnapshotCount);

    uint64_t final_bucket_sum = 0;

    for (uint64_t bucket : final_snapshot.buckets)
    {
        final_bucket_sum += bucket;
    }

    std::cout << "Stage 4 Inconsistency Test\n";
    std::cout << "Writers: " << kWriterCount << '\n';
    std::cout << "Snapshots: " << kSnapshotCount << '\n';
    std::cout << "Broken snapshots: " << broken_snapshots
              << " (" << broken_percent << "%)\n";
    std::cout << "Sum < count: " << sum_less_than_count << '\n';
    std::cout << "Sum > count: " << sum_greater_than_count << '\n';
    std::cout << '\n';

    std::cout << "Writer operations: " << total_operations << '\n';
    std::cout << "Final count: " << final_snapshot.count << '\n';
    std::cout << "Final bucket sum: " << final_bucket_sum << '\n';
}

int main()
{
    /*
    stage_0();
    stage_1_1();
    stage_1_2();
    */
    stage_2_1();
    stage_2_test();
    stage_3_1();
    stage_3_test();
    stage_4_1();
    stage_4_test();
    return 0;
}
