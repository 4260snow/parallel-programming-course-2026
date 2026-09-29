
#pragma once

#include "collector.hpp"

#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

struct ThreadState
{
    std::array<std::atomic<uint64_t>, BUCKET_COUNT> buckets{};
    std::atomic<uint64_t> count{0};
    std::atomic<uint64_t> sum{0};
    std::atomic<uint64_t> min{UINT64_MAX};
    std::atomic<uint64_t> max{0};
};

class ThreadLocalCollector : public MetricsCollector
{
public:
    ThreadLocalCollector() = default;
    void record(uint64_t value) override;
    Snapshot snapshot() override;

private:
    struct TLSSlot
    {
        uint64_t collector_id = 0;
        ThreadState *state = nullptr;
    };

    static uint64_t next_collector_id();

    ThreadState *get_my_state();

    uint64_t calc_percentile(std::array<uint64_t, BUCKET_COUNT> &, uint64_t, uint64_t);

    const uint64_t id_ = next_collector_id();

    std::mutex list_mutex_;
    std::vector<std::unique_ptr<ThreadState>> states_;
};