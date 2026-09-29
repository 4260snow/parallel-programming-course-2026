#pragma once

#include "collector.hpp"

#include <mutex>

class EmptyMutexMetricsCollector : public MetricsCollector
{
public:
    EmptyMutexMetricsCollector() = default;
    void record(uint64_t value) override;
    Snapshot snapshot() override;

private:
    std::mutex mutex_;
};