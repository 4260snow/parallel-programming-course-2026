#pragma once

#include "collector.hpp"

#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

struct Buf
{
    std::array<uint64_t, 256> buckets{};
    uint64_t count = 0;
    uint64_t sum = 0;
    uint64_t min = UINT64_MAX;
    uint64_t max = 0;

    void clear()
    {
        buckets.fill(0);
        count = 0;
        sum = 0;
        min = UINT64_MAX;
        max = 0;
    }
};

struct alignas(64) ThreadBuffers
{
    std::atomic<int> inside{-1};
    Buf buf[2];
};

class DoubleBufferCollector : public MetricsCollector
{
public:
    DoubleBufferCollector() = default;
    void record(uint64_t value) override;
    Snapshot snapshot() override;

private:
    static constexpr int kNowhere = -1;

    struct TLSSlot
    {
        uint64_t collector_id = 0;
        ThreadBuffers *buffers = nullptr;
    };

    static uint64_t next_collector_id();

    ThreadBuffers *get_my_buffers();

    uint64_t calc_percentile(std::array<uint64_t, BUCKET_COUNT> &, uint64_t, uint64_t);

    const uint64_t id_ = next_collector_id();

    std::atomic<int> active_{0};

    std::mutex snap_mutex_;
    std::vector<std::unique_ptr<ThreadBuffers>> all_buffers_;

    std::array<uint64_t, BUCKET_COUNT> global_buckets_{};
    uint64_t global_count_ = 0;
    uint64_t global_sum_ = 0;
    uint64_t global_min_ = UINT64_MAX;
    uint64_t global_max_ = 0;
};
