#pragma once

#include "collector.hpp"

class BaseMetricsCollector : public MetricsCollector {
    public:
        BaseMetricsCollector() = default;
        void record(uint64_t value) override;
        Snapshot snapshot() override;
    private:
        uint64_t calc_percentile(std::array<uint64_t, BUCKET_COUNT> &, uint64_t, uint64_t);

        std::array<uint64_t, BUCKET_COUNT> gist_{};
        uint64_t count_ = 0;
        uint64_t sum_ = 0;
        uint64_t min_ = UINT64_MAX;
        uint64_t max_ = 0;
};
