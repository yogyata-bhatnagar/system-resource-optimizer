#include "core/analyzer.h"

#include <iomanip>
#include <sstream>

#include "core/cpu_scheduler.h"
#include "core/disk_scheduler.h"
#include "core/memory_manager.h"

namespace sro {
namespace {

std::string f2(double v) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(2) << v;
    return os.str();
}

enum class CpuMetric { Response, Turnaround, Waiting };

CpuMetric cpuMetricFor(WorkloadType t) {
    switch (t) {
        case WorkloadType::WebServer: return CpuMetric::Response;
        case WorkloadType::Batch: return CpuMetric::Turnaround;
        default: return CpuMetric::Waiting;
    }
}

const char* cpuMetricName(CpuMetric m) {
    switch (m) {
        case CpuMetric::Response: return "average response time";
        case CpuMetric::Turnaround: return "average turnaround time";
        case CpuMetric::Waiting: return "average waiting time";
    }
    return "";
}

const char* cpuReason(WorkloadType t) {
    switch (t) {
        case WorkloadType::WebServer: return "Interactive requests need a quick first response.";
        case WorkloadType::Batch: return "Long jobs are judged by how soon each one completes.";
        case WorkloadType::DataProcessing: return "Jobs should spend as little time as possible waiting in the ready queue.";
        case WorkloadType::Storage: return "CPU bursts are short, so keeping queue waiting low keeps I/O requests flowing.";
    }
    return "";
}

double cpuValue(const CpuResult& r, CpuMetric m) {
    switch (m) {
        case CpuMetric::Response: return r.avgResponse;
        case CpuMetric::Turnaround: return r.avgTurnaround;
        case CpuMetric::Waiting: return r.avgWaiting;
    }
    return 0;
}

Comparison compareCpu(const Workload& w, std::string& bestName) {
    Comparison c;
    c.title = "CPU Scheduling";
    c.headers = {"Algorithm", "Avg Waiting", "Avg Turnaround", "Avg Response", "CPU Util %", "Throughput"};
    struct Entry { CpuAlgo a; bool pre; };
    const Entry entries[] = {{CpuAlgo::FCFS, false}, {CpuAlgo::SJF, false}, {CpuAlgo::SRTF, false},
                             {CpuAlgo::Priority, false}, {CpuAlgo::Priority, true},
                             {CpuAlgo::RoundRobin, false}};
    const CpuMetric metric = cpuMetricFor(w.type);
    double bestVal = 0;
    for (const auto& e : entries) {
        CpuResult r = runCpuScheduling(e.a, w.processes, w.quantum, e.pre);
        std::string name = cpuAlgoName(e.a, e.pre);
        if (e.a == CpuAlgo::RoundRobin) name += " (q=" + std::to_string(w.quantum) + ")";
        c.rows.push_back({name, f2(r.avgWaiting), f2(r.avgTurnaround), f2(r.avgResponse),
                          f2(r.cpuUtilization), f2(r.throughput)});
        double v = cpuValue(r, metric);
        if (c.best < 0 || v < bestVal - 1e-9) { bestVal = v; c.best = static_cast<int>(c.rows.size()) - 1; }
    }
    if (c.best >= 0) {
        bestName = c.rows[c.best][0];
        c.note = "Recommended by lowest " + std::string(cpuMetricName(metric)) + " (" + f2(bestVal) +
                 "). " + cpuReason(w.type) +
                 " Note: priority scheduling can starve low-priority jobs and SJF/SRTF can starve long jobs.";
    }
    return c;
}

Comparison compareAlloc(const Workload& w, std::string& bestName) {
    Comparison c;
    c.title = "Memory Allocation";
    c.headers = {"Strategy", "Utilization %", "Internal Frag", "External Frag", "Unallocated"};
    const AllocStrategy ss[] = {AllocStrategy::FirstFit, AllocStrategy::BestFit, AllocStrategy::WorstFit};
    std::vector<AllocResult> rs;
    for (auto s : ss) {
        AllocResult r = runAllocation(s, w.blockSizes, w.procSizes);
        c.rows.push_back({allocName(s), f2(r.utilization), std::to_string(r.internalFrag),
                          std::to_string(r.externalFrag), std::to_string(r.unallocatedCount)});
        rs.push_back(r);
        if (c.best < 0) { c.best = 0; continue; }
        const AllocResult& b = rs[c.best];
        bool better = r.unallocatedCount < b.unallocatedCount ||
                      (r.unallocatedCount == b.unallocatedCount && r.utilization > b.utilization + 1e-9) ||
                      (r.unallocatedCount == b.unallocatedCount && r.utilization == b.utilization &&
                       r.internalFrag < b.internalFrag);
        if (better) c.best = static_cast<int>(rs.size()) - 1;
    }
    if (c.best >= 0) {
        bestName = c.rows[c.best][0];
        c.note = "Recommended: fewest rejected processes first, then highest memory utilization, then least internal fragmentation.";
    }
    return c;
}

Comparison comparePaging(const Workload& w, std::string& bestName) {
    Comparison c;
    c.title = "Page Replacement (" + std::to_string(w.frames) + " frames)";
    c.headers = {"Algorithm", "Page Faults", "Page Hits", "Hit Ratio %"};
    const PageAlgo as[] = {PageAlgo::FIFO, PageAlgo::LRU, PageAlgo::Optimal};
    int faults[3] = {0, 0, 0};
    for (int i = 0; i < 3; ++i) {
        PageResult r = runPageReplacement(as[i], w.pageRefs, w.frames);
        faults[i] = r.faults;
        c.rows.push_back({pageAlgoName(as[i]), std::to_string(r.faults), std::to_string(r.hits), f2(r.hitRatio)});
    }
    // Optimal needs future knowledge, so it is only a lower bound, never a recommendation.
    c.best = (faults[1] <= faults[0]) ? 1 : 0;
    bestName = c.rows[c.best][0];
    c.note = "Recommended: fewest faults among implementable algorithms (FIFO, LRU). Optimal (" +
             std::to_string(faults[2]) + " faults) needs future knowledge, so it is the theoretical lower bound.";
    return c;
}

Comparison compareDisk(const Workload& w, std::string& bestName) {
    Comparison c;
    c.title = "Disk Scheduling";
    c.headers = {"Algorithm", "Total Head Movement", "Avg Seek / Request"};
    const DiskAlgo ds[] = {DiskAlgo::FCFS, DiskAlgo::SSTF, DiskAlgo::SCAN, DiskAlgo::CSCAN, DiskAlgo::LOOK};
    long bestMove = 0;
    for (auto d : ds) {
        DiskResult r = runDiskScheduling(d, w.diskRequests, w.diskHead, w.diskSize, w.diskUp);
        c.rows.push_back({diskAlgoName(d), std::to_string(r.totalMovement), f2(r.avgSeek)});
        if (c.best < 0 || r.totalMovement < bestMove) { bestMove = r.totalMovement; c.best = static_cast<int>(c.rows.size()) - 1; }
    }
    bestName = c.rows[c.best][0];
    c.note = "Recommended by least total head movement (" + std::to_string(bestMove) + " cylinders).";
    if (bestName == "SSTF")
        c.note += " Caution: SSTF can starve distant requests; LOOK or SCAN give fairer service.";
    if (bestName == "SCAN" || bestName == "C-SCAN")
        c.note += " LOOK is usually equal or better because it does not travel to the disk edge unnecessarily.";
    return c;
}

}  // namespace

AnalysisReport analyzeWorkload(const Workload& w) {
    AnalysisReport rep;
    rep.tables.push_back(compareCpu(w, rep.cpuBest));
    rep.tables.push_back(compareAlloc(w, rep.allocBest));
    rep.tables.push_back(comparePaging(w, rep.pageBest));
    rep.tables.push_back(compareDisk(w, rep.diskBest));

    std::ostringstream os;
    os << "Workload: " << workloadName(w.type) << "\n" << workloadDescription(w.type) << "\n\n"
       << "Recommended strategy\n"
       << "  CPU scheduling    : " << rep.cpuBest << "\n"
       << "  Memory allocation : " << rep.allocBest << "\n"
       << "  Page replacement  : " << rep.pageBest << "\n"
       << "  Disk scheduling   : " << rep.diskBest << "\n";
    rep.summary = os.str();
    return rep;
}

}  // namespace sro
