#pragma once
#include <vector>

namespace sro {

// ---------- Contiguous allocation into fixed partitions ----------
enum class AllocStrategy { FirstFit, BestFit, WorstFit };

struct AllocResult {
    std::vector<int> blockSizes;
    std::vector<int> procSizes;
    std::vector<int> assignedBlock;  // per process: block index or -1
    std::vector<int> blockUsedBy;    // per block: process index or -1
    long totalMemory = 0;
    long allocatedMemory = 0;        // sum of sizes of allocated processes
    long internalFrag = 0;           // wasted space inside used blocks
    long unusedBlocksMemory = 0;     // total size of blocks left empty
    long externalFrag = 0;           // free memory that is unusable because processes were rejected
    int unallocatedCount = 0;
    double utilization = 0;          // allocatedMemory / totalMemory (percent)
};

const char* allocName(AllocStrategy s);
AllocResult runAllocation(AllocStrategy s, const std::vector<int>& blocks,
                          const std::vector<int>& procs);

// ---------- Paging / page replacement ----------
enum class PageAlgo { FIFO, LRU, Optimal };

struct PageStep {
    int page = 0;
    bool fault = false;
    int victim = -1;            // page evicted (-1 = none)
    std::vector<int> frames;    // -1 = empty frame
};

struct PageResult {
    std::vector<PageStep> steps;
    int faults = 0;
    int hits = 0;
    double hitRatio = 0;        // percent
    double faultRatio = 0;      // percent
};

const char* pageAlgoName(PageAlgo a);
PageResult runPageReplacement(PageAlgo a, const std::vector<int>& refs, int frameCount);

}  // namespace sro
