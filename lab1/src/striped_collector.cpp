
#include "striped_collector.hpp"

#include <algorithm>

void StripedMetricsCollector::record(uint64_t value)
{
    const uint64_t bucket = std::min<uint64_t>(value / BUCKET_WIDTH, BUCKET_COUNT - 1);
    const uint64_t stripe = bucket % kStripeCount;

    {
        std::lock_guard<std::mutex> lock(mutexes_[stripe]);
        ++gist_[bucket];
    }

    count_.fetch_add(1, std::memory_order_relaxed);
    sum_.fetch_add(value, std::memory_order_relaxed);

    uint64_t min = min_.load(std::memory_order_relaxed);
    while (value < min && !min_.compare_exchange_weak(min, value, std::memory_order_relaxed,
                                                      std::memory_order_relaxed))
    {
    }

    uint64_t max = max_.load(std::memory_order_relaxed);
    while (value > max && !max_.compare_exchange_weak(max, value, std::memory_order_relaxed,
                                                      std::memory_order_relaxed))
    {
    }
}

Snapshot StripedMetricsCollector::snapshot()
{
    std::array<uint64_t, BUCKET_COUNT> buckets{};

    for (uint64_t stripe = 0; stripe < kStripeCount; ++stripe)
    {
        std::lock_guard<std::mutex> lock(mutexes_[stripe]);

        for (uint64_t bucket = stripe; bucket < BUCKET_COUNT;
             bucket += kStripeCount)
        {
            buckets[bucket] = gist_[bucket];
        }
    }

    Snapshot result;
    result.buckets = buckets;
    result.count = count_.load(std::memory_order_relaxed);
    result.sum = sum_.load(std::memory_order_relaxed);
    result.min = result.count == 0 ? 0 : min_.load(std::memory_order_relaxed);
    result.max = result.count == 0 ? 0 : max_.load(std::memory_order_relaxed);

    if (result.count == 0)
    {
        return result;
    }

    result.p50 = calc_percentile(result.buckets, result.count, 50);
    result.p99 = calc_percentile(result.buckets, result.count, 99);

    return result;
}

uint64_t StripedMetricsCollector::calc_percentile(std::array<uint64_t, BUCKET_COUNT> &buckets,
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