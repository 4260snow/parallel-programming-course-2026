#pragma once

#include <array>
#include <cstdint>

const uint16_t BUCKET_COUNT = 256;
const uint16_t BUCKET_WIDTH = 4;

struct Snapshot {
    std::array<uint64_t, BUCKET_COUNT> buckets;
    uint64_t count;
    uint64_t sum;
    uint64_t min;
    uint64_t max;
    uint64_t p50;
    uint64_t p99;
};

class MetricsCollector {
public:
    virtual ~MetricsCollector() = default;
    virtual void record(uint64_t value) = 0;
    virtual Snapshot snapshot() = 0;
};
