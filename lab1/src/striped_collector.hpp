#pragma once

#include "collector.hpp"

#include <atomic>
#include <mutex>

class StripedMetricsCollector : public MetricsCollector
{
public:
    StripedMetricsCollector() = default;
    void record(uint64_t value) override;
    Snapshot snapshot() override;

private:
    static constexpr uint64_t kStripeCount = 16;

    uint64_t calc_percentile(std::array<uint64_t, BUCKET_COUNT> &, uint64_t, uint64_t);

    std::array<uint64_t, BUCKET_COUNT> gist_{};
    std::array<std::mutex, kStripeCount> mutexes_;

    std::atomic<uint64_t> count_{0};
    std::atomic<uint64_t> sum_{0};
    std::atomic<uint64_t> min_{UINT64_MAX};
    std::atomic<uint64_t> max_{0};
};