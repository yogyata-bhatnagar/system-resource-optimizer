// Self-checking tests for the simulation engines (no Qt needed).
#include <cmath>
#include <cstdio>
#include <vector>

#include "core/analyzer.h"
#include "core/cpu_scheduler.h"
#include "core/csv_io.h"
#include "core/disk_scheduler.h"
#include "core/memory_manager.h"
#include "core/workloads.h"

using namespace sro;

static int failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) { std::printf("FAIL line %d: %s\n", __LINE__, #cond); ++failures; } \
    } while (0)
static bool near(double a, double b) { return std::fabs(a - b) < 1e-6; }

static Process P(int pid, int arr, int burst, int pr = 1) {
    Process p; p.pid = pid; p.arrival = arr; p.burst = burst; p.priority = pr; return p;
}

int main() {
    // ---- CPU ----
    std::vector<Process> a = {P(1, 0, 5), P(2, 1, 3), P(3, 2, 8), P(4, 3, 6)};
    CHECK(near(runCpuScheduling(CpuAlgo::FCFS, a).avgWaiting, 5.75));
    CHECK(near(runCpuScheduling(CpuAlgo::SJF, a).avgWaiting, 5.25));

    std::vector<Process> b = {P(1, 0, 8), P(2, 1, 4), P(3, 2, 9), P(4, 3, 5)};
    CpuResult srtf = runCpuScheduling(CpuAlgo::SRTF, b);
    CHECK(near(srtf.avgWaiting, 6.5));
    CHECK(srtf.procs[1].completion == 5);

    std::vector<Process> c = {P(1, 0, 24), P(2, 0, 3), P(3, 0, 3)};
    CpuResult rr = runCpuScheduling(CpuAlgo::RoundRobin, c, 4);
    CHECK(near(rr.avgWaiting, 17.0 / 3.0));
    CHECK(near(rr.cpuUtilization, 100.0));

    std::vector<Process> d = {P(1, 0, 4, 2), P(2, 1, 3, 1), P(3, 2, 1, 3)};
    CpuResult pn = runCpuScheduling(CpuAlgo::Priority, d, 2, false);
    CHECK(pn.procs[0].completion == 4 && pn.procs[1].completion == 7 && pn.procs[2].completion == 8);
    CpuResult pp = runCpuScheduling(CpuAlgo::Priority, d, 2, true);
    CHECK(pp.procs[1].completion == 4);  // P2 preempts P1 at t=1

    std::vector<Process> gap = {P(1, 0, 2), P(2, 6, 2)};  // idle gap 2..6
    CpuResult g = runCpuScheduling(CpuAlgo::FCFS, gap);
    CHECK(g.gantt.size() == 3 && g.gantt[1].pid == -1);
    CHECK(near(g.cpuUtilization, 50.0));

    // ---- Memory allocation ----
    std::vector<int> blocks = {100, 500, 200, 300, 600}, procs = {212, 417, 112, 426};
    CHECK(runAllocation(AllocStrategy::FirstFit, blocks, procs).unallocatedCount == 1);
    CHECK(runAllocation(AllocStrategy::BestFit, blocks, procs).unallocatedCount == 0);
    CHECK(runAllocation(AllocStrategy::WorstFit, blocks, procs).unallocatedCount == 1);
    AllocResult bf = runAllocation(AllocStrategy::BestFit, blocks, procs);
    CHECK(bf.assignedBlock[0] == 3 && bf.assignedBlock[1] == 1 && bf.assignedBlock[3] == 4);

    // ---- Page replacement ----
    std::vector<int> refs = {7, 0, 1, 2, 0, 3, 0, 4, 2, 3, 0, 3, 2, 1, 2, 0, 1, 7, 0, 1};
    CHECK(runPageReplacement(PageAlgo::FIFO, refs, 3).faults == 15);
    CHECK(runPageReplacement(PageAlgo::LRU, refs, 3).faults == 12);
    CHECK(runPageReplacement(PageAlgo::Optimal, refs, 3).faults == 9);

    // ---- Disk ----
    std::vector<int> req = {98, 183, 37, 122, 14, 124, 65, 67};
    CHECK(runDiskScheduling(DiskAlgo::FCFS, req, 53, 200).totalMovement == 640);
    CHECK(runDiskScheduling(DiskAlgo::SSTF, req, 53, 200).totalMovement == 236);
    CHECK(runDiskScheduling(DiskAlgo::SCAN, req, 53, 200, false).totalMovement == 236);
    CHECK(runDiskScheduling(DiskAlgo::SCAN, req, 53, 200, true).totalMovement == 331);
    CHECK(runDiskScheduling(DiskAlgo::CSCAN, req, 53, 200, true).totalMovement == 382);
    CHECK(runDiskScheduling(DiskAlgo::LOOK, req, 53, 200, true).totalMovement == 299);

    // ---- Parsing / CSV ----
    std::vector<int> v;
    CHECK(parseIntList("1, 2 3;4\n-5", v) && v.size() == 5 && v[4] == -5);
    CHECK(!parseIntList("1, x, 3", v));
    std::vector<Process> back;
    std::string err;
    CHECK(saveProcessesCsv("/tmp/sro_test.csv", a));
    CHECK(loadProcessesCsv("/tmp/sro_test.csv", back, err) && back.size() == 4 && back[2].burst == 8);

    // ---- Workloads + analysis run end to end for every scenario ----
    for (int t = 0; t < 4; ++t) {
        Workload w1 = generateWorkload(static_cast<WorkloadType>(t), 42);
        Workload w2 = generateWorkload(static_cast<WorkloadType>(t), 42);
        CHECK(w1.pageRefs == w2.pageRefs && w1.diskRequests == w2.diskRequests);  // reproducible
        AnalysisReport rep = analyzeWorkload(w1);
        CHECK(rep.tables.size() == 4);
        for (const auto& tb : rep.tables) CHECK(tb.best >= 0 && !tb.rows.empty());
        std::printf("[%s] CPU=%s | alloc=%s | paging=%s | disk=%s\n", workloadName(w1.type),
                    rep.cpuBest.c_str(), rep.allocBest.c_str(), rep.pageBest.c_str(), rep.diskBest.c_str());
    }

    if (failures == 0) std::printf("ALL TESTS PASSED\n");
    return failures == 0 ? 0 : 1;
}
