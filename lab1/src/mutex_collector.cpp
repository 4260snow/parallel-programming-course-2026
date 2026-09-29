
#include "mutex_collector.hpp"

#include <algorithm>

void MutexMetricsCollector::record(uint64_t value)
{
    std::lock_guard<std::mutex> lock(mutex_);

    const uint64_t bucket = std::min<uint64_t>(value / BUCKET_WIDTH, BUCKET_COUNT - 1);

    ++gist_[bucket];
    ++count_;
    sum_ += value;

    min_ = value;
    max_ = value;
}

Snapshot MutexMetricsCollector::snapshot()
{
    std::lock_guard<std::mutex> lock(mutex_);

    Snapshot result;
    result.buckets = gist_;
    result.count = count_;
    result.sum = sum_;
    result.min = min_;
    result.max = max_;

    if (result.count == 0)
    {
        return result;
    }

    result.p50 = calc_percentile(result.buckets, result.count, 50);
    result.p99 = calc_percentile(result.buckets, result.count, 99);

    return result;
}

uint64_t MutexMetricsCollector::calc_percentile(std::array<uint64_t, BUCKET_COUNT> &buckets,
                                               uint64_t count, uint64_t percentile)
{
    const uint64_t rank = (count * percentile + 99) / 100;

    uint64_t cumulative = 0;
    for (uint64_t i = 0; i < BUCKET_COUNT; ++i)
    {
        cumulative += buckets[i];
        if (cumulative >= rank)
        {
            return i * BUCKET_WIDTH;
        }
    }

    return (BUCKET_COUNT - 1) * BUCKET_WIDTH;
}
