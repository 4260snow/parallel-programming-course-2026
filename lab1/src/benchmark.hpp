#pragma once

#include "collector.hpp"

#include <vector>

std::vector<uint64_t> generate(uint64_t count, uint64_t seed);

double run(MetricsCollector &collector, std::vector<uint64_t> &values,
           int thread_count, int seconds);

double median(std::vector<double> values);
