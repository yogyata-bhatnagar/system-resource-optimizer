#pragma once
#include "core/types.h"

namespace sro {

enum class CpuAlgo { FCFS, SJF, SRTF, Priority, RoundRobin };

struct CpuResult {
    std::vector<Process> procs;      // same order as the input
    std::vector<GanttSlice> gantt;
    double avgWaiting = 0;
    double avgTurnaround = 0;
    double avgResponse = 0;
    double cpuUtilization = 0;       // percent
    double throughput = 0;           // processes per time unit
    int totalTime = 0;               // last completion - first arrival
};

const char* cpuAlgoName(CpuAlgo algo, bool preemptivePriority = false);

// SJF = non-preemptive shortest job first, SRTF = preemptive SJF.
// Priority is non-preemptive unless preemptivePriority is true.
CpuResult runCpuScheduling(CpuAlgo algo, std::vector<Process> procs,
                           int quantum = 2, bool preemptivePriority = false);

}  // namespace sro
