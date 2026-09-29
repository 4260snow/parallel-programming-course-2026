#include "double_buffer_collector.hpp"

#include <algorithm>
#include <thread>

uint64_t DoubleBufferCollector::next_collector_id()
{
    static std::atomic<uint64_t> counter{1};

    return counter.fetch_add(1, std::memory_order_relaxed);
}

ThreadBuffers *DoubleBufferCollector::get_my_buffers()
{
    static thread_local TLSSlot slot;

    if (slot.collector_id == id_)
    {
        return slot.buffers;
    }

    auto buffers = std::make_unique<ThreadBuffers>();
    ThreadBuffers *raw_buffers = buffers.get();

    {
        std::lock_guard<std::mutex> lock(snap_mutex_);
        all_buffers_.push_back(std::move(buffers));
    }

    slot.collector_id = id_;
    slot.buffers = raw_buffers;

    return raw_buffers;
}

void DoubleBufferCollector::record(uint64_t value)
{
    ThreadBuffers *buffers = get_my_buffers();

    int buffer_index;

    while (true)
    {
        buffer_index = active_.load(std::memory_order_seq_cst);

        buffers->inside.store(buffer_index, std::memory_order_seq_cst);

        if (active_.load(std::memory_order_seq_cst) == buffer_index)
        {
            break;
        }

        buffers->inside.store(kNowhere, std::memory_order_seq_cst);
    }

    Buf &buffer = buffers->buf[buffer_index];

    const uint64_t bucket = std::min<uint64_t>(value / BUCKET_WIDTH, BUCKET_COUNT - 1);

    ++buffer.buckets[bucket];
    ++buffer.count;
    buffer.sum += value;

    if (buffer.count == 1)
    {
        buffer.min = value;
        buffer.max = value;
    }
    else
    {
        buffer.min = std::min(buffer.min, value);
        buffer.max = std::max(buffer.max, value);
    }

    buffers->inside.store(kNowhere, std::memory_order_release);
}

Snapshot DoubleBufferCollector::snapshot()
{
    std::lock_guard<std::mutex> lock(snap_mutex_);

    const int old_buffer = active_.load(std::memory_order_seq_cst);

    active_.store(1 - old_buffer, std::memory_order_seq_cst);

    for (const auto &buffers : all_buffers_)
    {
        while (buffers->inside.load(std::memory_order_seq_cst) == old_buffer)
        {
            std::this_thread::yield();
        }
    }

    for (const auto &buffers : all_buffers_)
    {
        const Buf &buffer = buffers->buf[old_buffer];

        for (uint64_t bucket = 0; bucket < BUCKET_COUNT; ++bucket)
        {
            global_buckets_[bucket] += buffer.buckets[bucket];
        }

        global_count_ += buffer.count;
        global_sum_ += buffer.sum;

        if (buffer.count > 0)
        {
            global_min_ = std::min(global_min_, buffer.min);
            global_max_ = std::max(global_max_, buffer.max);
        }
    }

    for (const auto &buffers : all_buffers_)
    {
        buffers->buf[old_buffer].clear();
    }

    Snapshot result;

    result.buckets = global_buckets_;
    result.count = global_count_;
    result.sum = global_sum_;

    if (global_count_ == 0)
    {
        result.min = 0;
        result.max = 0;
        return result;
    }

    result.min = global_min_;
    result.max = global_max_;
    result.p50 = calc_percentile(global_buckets_, global_count_, 50);
    result.p99 = calc_percentile(global_buckets_, global_count_, 99);

    return result;
}

uint64_t DoubleBufferCollector::calc_percentile(std::array<uint64_t, BUCKET_COUNT> &buckets,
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
