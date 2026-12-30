#pragma once
#include <string>
#include <vector>

#include "core/workloads.h"

namespace sro {

// One comparison table (e.g. all CPU algorithms side by side).
struct Comparison {
    std::string title;
    std::vector<std::string> headers;
    std::vector<std::vector<std::string>> rows;
    int best = -1;           // row index of the recommended strategy
    std::string note;        // why it was picked / caveats
};

struct AnalysisReport {
    std::vector<Comparison> tables;   // CPU, allocation, page replacement, disk
    std::string cpuBest, allocBest, pageBest, diskBest;
    std::string summary;
};

// Runs every algorithm of every module on the workload data and recommends one
// strategy per module, using the criteria that matter for the workload type.
AnalysisReport analyzeWorkload(const Workload& w);

}  // namespace sro
