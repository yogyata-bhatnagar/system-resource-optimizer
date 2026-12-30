#include "core/memory_manager.h"

#include <algorithm>
#include <climits>

namespace sro {

const char* allocName(AllocStrategy s) {
    switch (s) {
        case AllocStrategy::FirstFit: return "First Fit";
        case AllocStrategy::BestFit: return "Best Fit";
        case AllocStrategy::WorstFit: return "Worst Fit";
    }
    return "?";
}

AllocResult runAllocation(AllocStrategy s, const std::vector<int>& blocks,
                          const std::vector<int>& procs) {
    AllocResult r;
    r.blockSizes = blocks;
    r.procSizes = procs;
    r.assignedBlock.assign(procs.size(), -1);
    r.blockUsedBy.assign(blocks.size(), -1);

    for (size_t pi = 0; pi < procs.size(); ++pi) {
        int chosen = -1;
        for (size_t bi = 0; bi < blocks.size(); ++bi) {
            if (r.blockUsedBy[bi] != -1 || blocks[bi] < procs[pi]) continue;
            if (s == AllocStrategy::FirstFit) { chosen = static_cast<int>(bi); break; }
            if (chosen == -1) chosen = static_cast<int>(bi);
            else if (s == AllocStrategy::BestFit && blocks[bi] < blocks[chosen]) chosen = static_cast<int>(bi);
            else if (s == AllocStrategy::WorstFit && blocks[bi] > blocks[chosen]) chosen = static_cast<int>(bi);
        }
        if (chosen != -1) {
            r.assignedBlock[pi] = chosen;
            r.blockUsedBy[chosen] = static_cast<int>(pi);
        } else {
            ++r.unallocatedCount;
        }
    }

    for (size_t bi = 0; bi < blocks.size(); ++bi) {
        r.totalMemory += blocks[bi];
        if (r.blockUsedBy[bi] >= 0) {
            int sz = procs[r.blockUsedBy[bi]];
            r.allocatedMemory += sz;
            r.internalFrag += blocks[bi] - sz;
        } else {
            r.unusedBlocksMemory += blocks[bi];
        }
    }
    // Unused blocks are, by construction, too small for every rejected process:
    // that free-but-unusable memory is external fragmentation.
    r.externalFrag = r.unallocatedCount > 0 ? r.unusedBlocksMemory : 0;
    r.utilization = r.totalMemory > 0 ? 100.0 * r.allocatedMemory / r.totalMemory : 0.0;
    return r;
}

const char* pageAlgoName(PageAlgo a) {
    switch (a) {
        case PageAlgo::FIFO: return "FIFO";
        case PageAlgo::LRU: return "LRU";
        case PageAlgo::Optimal: return "Optimal";
    }
    return "?";
}

PageResult runPageReplacement(PageAlgo a, const std::vector<int>& refs, int frameCount) {
    PageResult r;
    frameCount = std::max(1, frameCount);
    std::vector<int> fr(frameCount, -1), lastUsed(frameCount, -1);
    int fifoPtr = 0;
    const int n = static_cast<int>(refs.size());

    for (int i = 0; i < n; ++i) {
        const int page = refs[i];
        int hitIdx = -1;
        for (int f = 0; f < frameCount; ++f)
            if (fr[f] == page) { hitIdx = f; break; }

        PageStep st;
        st.page = page;
        if (hitIdx >= 0) {
            st.fault = false;
            lastUsed[hitIdx] = i;
            ++r.hits;
        } else {
            st.fault = true;
            ++r.faults;
            int slot = -1;
            for (int f = 0; f < frameCount; ++f)
                if (fr[f] == -1) { slot = f; break; }
            if (slot < 0) {
                if (a == PageAlgo::FIFO) {
                    slot = fifoPtr;
                    fifoPtr = (fifoPtr + 1) % frameCount;
                } else if (a == PageAlgo::LRU) {
                    slot = 0;
                    for (int f = 1; f < frameCount; ++f)
                        if (lastUsed[f] < lastUsed[slot]) slot = f;
                } else {  // Optimal: evict the page used farthest in the future
                    int bestNext = -1;
                    slot = 0;
                    for (int f = 0; f < frameCount; ++f) {
                        int nextUse = INT_MAX;
                        for (int j = i + 1; j < n; ++j)
                            if (refs[j] == fr[f]) { nextUse = j; break; }
                        if (nextUse > bestNext) { bestNext = nextUse; slot = f; }
                    }
                }
                st.victim = fr[slot];
            }
            fr[slot] = page;
            lastUsed[slot] = i;
        }
        st.frames = fr;
        r.steps.push_back(std::move(st));
    }
    if (n > 0) {
        r.hitRatio = 100.0 * r.hits / n;
        r.faultRatio = 100.0 * r.faults / n;
    }
    return r;
}

}  // namespace sro
