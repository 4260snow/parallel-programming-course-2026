
#include "thread_local_collector.hpp"

#include <algorithm>
#include <utility>

uint64_t ThreadLocalCollector::next_collector_id()
{
    static std::atomic<uint64_t> counter{1};
    return counter.fetch_add(1, std::memory_order_relaxed);
}

ThreadState *ThreadLocalCollector::get_my_state()
{
    static thread_local TLSSlot slot;

    if (slot.collector_id == id_)
    {
        return slot.state;
    }

    auto state = std::make_unique<ThreadState>();
    ThreadState *raw_state = state.get();

    {
        std::lock_guard<std::mutex> lock(list_mutex_);
        states_.push_back(std::move(state));
    }

    slot.collector_id = id_;
    slot.state = raw_state;

    return raw_state;
}

void ThreadLocalCollector::record(uint64_t value)
{
    ThreadState *state = get_my_state();

    const uint64_t bucket = std::min<uint64_t>(value / BUCKET_WIDTH, BUCKET_COUNT - 1);

    state->buckets[bucket].store(
        state->buckets[bucket].load(std::memory_order_relaxed) + 1,
        std::memory_order_relaxed);

    state->count.store(
        state->count.load(std::memory_order_relaxed) + 1,
        std::memory_order_relaxed);

    state->sum.store(
        state->sum.load(std::memory_order_relaxed) + value,
        std::memory_order_relaxed);

    const uint64_t current_min = state->min.load(std::memory_order_relaxed);

    if (value < current_min)
    {
        state->min.store(value, std::memory_order_relaxed);
    }

    const uint64_t current_max = state->max.load(std::memory_order_relaxed);

    if (value > current_max)
    {
        state->max.store(value, std::memory_order_relaxed);
    }
}

Snapshot ThreadLocalCollector::snapshot()
{
    std::vector<ThreadState *> states;

    {
        std::lock_guard<std::mutex> lock(list_mutex_);
        states.reserve(states_.size());

        for (const auto &state : states_)
        {
            states.push_back(state.get());
        }
    }

    std::array<uint64_t, BUCKET_COUNT> buckets{};
    uint64_t count = 0;
    uint64_t sum = 0;
    uint64_t min = UINT64_MAX;
    uint64_t max = 0;

    for (ThreadState *state : states)
    {
        for (uint64_t bucket = 0; bucket < BUCKET_COUNT; ++bucket)
        {
            buckets[bucket] += state->buckets[bucket].load(std::memory_order_relaxed);
        }

        count += state->count.load(std::memory_order_relaxed);
        sum += state->sum.load(std::memory_order_relaxed);

        min = std::min(min, state->min.load(std::memory_order_relaxed));

        max = std::max(max, state->max.load(std::memory_order_relaxed));
    }

    Snapshot result;
    result.buckets = buckets;
    result.count = count;
    result.sum = sum;

    if (count == 0)
    {
        result.min = 0;
        result.max = 0;
        return result;
    }

    result.min = min;
    result.max = max;
    result.p50 = calc_percentile(buckets, count, 50);
    result.p99 = calc_percentile(buckets, count, 99);

    return result;
}

uint64_t ThreadLocalCollector::calc_percentile(std::array<uint64_t, BUCKET_COUNT> &buckets,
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