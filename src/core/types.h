#pragma once
#include <string>
#include <vector>

namespace sro {

// A process used by the CPU-scheduling simulator.
// Lower priority number = higher priority.
struct Process {
    int pid = 0;
    int arrival = 0;
    int burst = 1;
    int priority = 1;
    // Filled in by the simulator
    int start = -1;       // first time the process got the CPU
    int completion = 0;
    int waiting = 0;
    int turnaround = 0;
    int response = 0;
};

// One block of the Gantt chart. pid == -1 means the CPU was idle.
struct GanttSlice {
    int pid;
    int start;
    int end;
};

}  // namespace sro
