#include "empty_mutex_collector.hpp"

void EmptyMutexMetricsCollector::record(uint64_t value)
{
    std::lock_guard<std::mutex> lock(mutex_);
}

Snapshot EmptyMutexMetricsCollector::snapshot()
{
    std::lock_guard<std::mutex> lock(mutex_);
    return {};
}