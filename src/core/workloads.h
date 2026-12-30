#pragma once
#include <string>
#include <vector>

#include "core/types.h"

namespace sro {

enum class WorkloadType { WebServer, Batch, DataProcessing, Storage };

// Everything needed to drive all three modules.
struct Workload {
    WorkloadType type = WorkloadType::WebServer;
    std::string name;
    std::string description;
    // CPU
    std::vector<Process> processes;
    int quantum = 2;
    // Memory
    std::vector<int> blockSizes;
    std::vector<int> procSizes;
    std::vector<int> pageRefs;
    int frames = 4;
    // Disk
    std::vector<int> diskRequests;
    int diskHead = 50;
    int diskSize = 200;
    bool diskUp = true;
};

const char* workloadName(WorkloadType t);
const char* workloadDescription(WorkloadType t);

// Deterministic for a given seed, so results can be reproduced.
Workload generateWorkload(WorkloadType t, unsigned seed);

}  // namespace sro
