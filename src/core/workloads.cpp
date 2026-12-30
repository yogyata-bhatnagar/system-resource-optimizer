#include "core/workloads.h"

#include <algorithm>
#include <random>

namespace sro {
namespace {

struct Rng {
    std::mt19937 g;
    explicit Rng(unsigned seed) : g(seed) {}
    int uni(int a, int b) { return std::uniform_int_distribution<int>(a, b)(g); }
    bool chance(int percent) { return uni(1, 100) <= percent; }
};

std::vector<int> randomSizes(Rng& r, int count, int lo, int hi, int step) {
    std::vector<int> v;
    for (int i = 0; i < count; ++i) v.push_back(r.uni(lo / step, hi / step) * step);
    return v;
}

void makeProcesses(Rng& r, Workload& w, int n, int arrMax, int bLo, int bHi, int prLo, int prHi) {
    for (int i = 0; i < n; ++i) {
        Process p;
        p.pid = i + 1;
        p.arrival = r.uni(0, arrMax);
        p.burst = r.uni(bLo, bHi);
        p.priority = r.uni(prLo, prHi);
        w.processes.push_back(p);
    }
    // Keep the first process at t=0 so the timeline starts immediately.
    if (!w.processes.empty()) w.processes[0].arrival = 0;
}

int clampCyl(int c, int size) { return std::clamp(c, 0, size - 1); }

}  // namespace

const char* workloadName(WorkloadType t) {
    switch (t) {
        case WorkloadType::WebServer: return "Web Server";
        case WorkloadType::Batch: return "Batch Processing";
        case WorkloadType::DataProcessing: return "Data Processing";
        case WorkloadType::Storage: return "Storage";
    }
    return "?";
}

const char* workloadDescription(WorkloadType t) {
    switch (t) {
        case WorkloadType::WebServer:
            return "Many short, bursty requests that arrive close together. Pages show strong "
                   "locality (a hot set is reused) and disk reads cluster in a few regions. "
                   "Fast response matters most.";
        case WorkloadType::Batch:
            return "A few long CPU-bound jobs. Memory access is mostly sequential loops and "
                   "disk access is largely sequential. Overall throughput and turnaround matter most.";
        case WorkloadType::DataProcessing:
            return "Medium-length jobs with shifting working sets, and random disk access over "
                   "the whole platter. Keeping waiting time low matters most.";
        case WorkloadType::Storage:
            return "Short CPU bursts but heavy, scattered disk traffic and wide random page "
                   "access. Reducing disk-head movement matters most.";
    }
    return "";
}

Workload generateWorkload(WorkloadType t, unsigned seed) {
    Rng r(seed * 2654435761u + static_cast<unsigned>(t) * 97u + 13u);
    Workload w;
    w.type = t;
    w.name = workloadName(t);
    w.description = workloadDescription(t);
    w.diskUp = true;

    switch (t) {
        case WorkloadType::WebServer: {
            makeProcesses(r, w, 10, 12, 1, 5, 1, 4);
            w.quantum = 2;
            w.blockSizes = randomSizes(r, 7, 100, 600, 50);
            w.procSizes = randomSizes(r, 6, 30, 250, 10);
            for (int i = 0; i < 24; ++i)
                w.pageRefs.push_back(r.chance(75) ? r.uni(0, 4) : r.uni(5, 12));
            w.frames = 4;
            w.diskSize = 200;
            w.diskHead = 50;
            int hot1 = r.uni(20, 60), hot2 = r.uni(120, 170);
            for (int i = 0; i < 12; ++i) {
                int hot = r.chance(50) ? hot1 : hot2;
                w.diskRequests.push_back(clampCyl(hot + r.uni(-15, 15), w.diskSize));
            }
            break;
        }
        case WorkloadType::Batch: {
            makeProcesses(r, w, 6, 4, 12, 30, 1, 3);
            w.quantum = 6;
            w.blockSizes = randomSizes(r, 5, 200, 800, 50);
            w.procSizes = randomSizes(r, 5, 100, 500, 10);
            for (int i = 0; i < 28; ++i) {
                int page = i % 7;
                if (r.chance(10)) page = r.uni(0, 9);  // a little noise
                w.pageRefs.push_back(page);
            }
            w.frames = 4;
            w.diskSize = 200;
            w.diskHead = 10;
            int pos = r.uni(5, 25);
            for (int i = 0; i < 10; ++i) {
                w.diskRequests.push_back(clampCyl(pos, w.diskSize));
                pos += r.uni(5, 20);
            }
            break;
        }
        case WorkloadType::DataProcessing: {
            makeProcesses(r, w, 8, 10, 3, 16, 1, 5);
            w.quantum = 4;
            w.blockSizes = randomSizes(r, 6, 100, 700, 50);
            w.procSizes = randomSizes(r, 6, 50, 400, 10);
            for (int phase = 0; phase < 3; ++phase)
                for (int i = 0; i < 8; ++i)
                    w.pageRefs.push_back(phase * 3 + r.uni(0, 3));
            w.frames = 4;
            w.diskSize = 200;
            w.diskHead = 100;
            for (int i = 0; i < 14; ++i) w.diskRequests.push_back(r.uni(0, w.diskSize - 1));
            break;
        }
        case WorkloadType::Storage: {
            makeProcesses(r, w, 8, 8, 1, 6, 1, 5);
            w.quantum = 3;
            w.blockSizes = randomSizes(r, 6, 100, 600, 50);
            w.procSizes = randomSizes(r, 6, 50, 350, 10);
            for (int i = 0; i < 24; ++i) w.pageRefs.push_back(r.uni(0, 15));
            w.frames = 5;
            w.diskSize = 200;
            w.diskHead = 100;
            int c1 = r.uni(10, 60), c2 = r.uni(140, 190);
            for (int i = 0; i < 20; ++i) {
                if (r.chance(70))
                    w.diskRequests.push_back(clampCyl((r.chance(50) ? c1 : c2) + r.uni(-20, 20), w.diskSize));
                else
                    w.diskRequests.push_back(r.uni(0, w.diskSize - 1));
            }
            break;
        }
    }
    return w;
}

}  // namespace sro
