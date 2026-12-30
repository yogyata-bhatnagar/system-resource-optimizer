#pragma once
#include <vector>

namespace sro {

enum class DiskAlgo { FCFS, SSTF, SCAN, CSCAN, LOOK };

struct DiskResult {
    std::vector<int> path;       // head positions in order; path[0] is the start
    long totalMovement = 0;      // cylinders travelled (C-SCAN return jump included)
    double avgSeek = 0;          // totalMovement / number of requests
    int requests = 0;
    int diskSize = 0;
};

const char* diskAlgoName(DiskAlgo a);

// diskSize = number of cylinders (0 .. diskSize-1). movingUp = initial direction
// of the head (towards higher cylinder numbers) for SCAN / C-SCAN / LOOK.
DiskResult runDiskScheduling(DiskAlgo a, std::vector<int> requests, int head,
                             int diskSize, bool movingUp = true);

}  // namespace sro
