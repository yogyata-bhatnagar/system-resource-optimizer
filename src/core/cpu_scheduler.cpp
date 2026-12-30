#include "core/cpu_scheduler.h"

#include <algorithm>
#include <climits>
#include <deque>
#include <functional>

namespace sro {
namespace {

void addSlice(std::vector<GanttSlice>& g, int pid, int s, int e) {
    if (e <= s) return;
    if (!g.empty() && g.back().pid == pid && g.back().end == s)
        g.back().end = e;
    else
        g.push_back({pid, s, e});
}

std::vector<Process> sanitize(std::vector<Process> ps) {
    for (auto& p : ps) {
        p.arrival = std::max(0, p.arrival);
        p.burst = std::max(1, p.burst);
        p.start = -1;
        p.completion = p.waiting = p.turnaround = p.response = 0;
    }
    return ps;
}

int firstArrival(const std::vector<Process>& ps) {
    int m = INT_MAX;
    for (const auto& p : ps) m = std::min(m, p.arrival);
    return m;
}

void finalize(CpuResult& r) {
    if (r.procs.empty()) return;
    double wt = 0, tat = 0, rt = 0;
    int minArr = INT_MAX, maxC = 0;
    long busy = 0;
    for (auto& p : r.procs) {
        p.turnaround = p.completion - p.arrival;
        p.waiting = p.turnaround - p.burst;
        p.response = p.start - p.arrival;
        wt += p.waiting;
        tat += p.turnaround;
        rt += p.response;
        minArr = std::min(minArr, p.arrival);
        maxC = std::max(maxC, p.completion);
    }
    for (const auto& s : r.gantt)
        if (s.pid != -1) busy += s.end - s.start;
    const double n = static_cast<double>(r.procs.size());
    r.totalTime = std::max(1, maxC - minArr);
    r.avgWaiting = wt / n;
    r.avgTurnaround = tat / n;
    r.avgResponse = rt / n;
    r.cpuUtilization = 100.0 * static_cast<double>(busy) / r.totalTime;
    r.throughput = n / r.totalTime;
}

// Tie-break used everywhere: smaller key, then earlier arrival, then smaller pid.
bool better(const Process& a, int ka, const Process& b, int kb) {
    if (ka != kb) return ka < kb;
    if (a.arrival != b.arrival) return a.arrival < b.arrival;
    return a.pid < b.pid;
}

// FCFS, SJF and non-preemptive priority differ only by the selection key.
CpuResult nonPreemptive(std::vector<Process> ps,
                        const std::function<int(const Process&)>& key) {
    CpuResult r;
    const int n = static_cast<int>(ps.size());
    std::vector<bool> done(n, false);
    int finished = 0;
    int t = firstArrival(ps);
    while (finished < n) {
        int pick = -1;
        for (int i = 0; i < n; ++i) {
            if (done[i] || ps[i].arrival > t) continue;
            if (pick < 0 || better(ps[i], key(ps[i]), ps[pick], key(ps[pick]))) pick = i;
        }
        if (pick < 0) {  // CPU idle until next arrival
            int nxt = INT_MAX;
            for (int i = 0; i < n; ++i)
                if (!done[i]) nxt = std::min(nxt, ps[i].arrival);
            addSlice(r.gantt, -1, t, nxt);
            t = nxt;
            continue;
        }
        ps[pick].start = t;
        addSlice(r.gantt, ps[pick].pid, t, t + ps[pick].burst);
        t += ps[pick].burst;
        ps[pick].completion = t;
        done[pick] = true;
        ++finished;
    }
    r.procs = std::move(ps);
    return r;
}

// SRTF and preemptive priority: re-decide at every time unit.
CpuResult preemptive(std::vector<Process> ps,
                     const std::function<int(const Process&, int)>& key) {
    CpuResult r;
    const int n = static_cast<int>(ps.size());
    std::vector<int> rem(n);
    for (int i = 0; i < n; ++i) rem[i] = ps[i].burst;
    int finished = 0;
    int t = firstArrival(ps);
    while (finished < n) {
        int pick = -1;
        for (int i = 0; i < n; ++i) {
            if (rem[i] <= 0 || ps[i].arrival > t) continue;
            if (pick < 0 || better(ps[i], key(ps[i], rem[i]), ps[pick], key(ps[pick], rem[pick])))
                pick = i;
        }
        if (pick < 0) {
            int nxt = INT_MAX;
            for (int i = 0; i < n; ++i)
                if (rem[i] > 0) nxt = std::min(nxt, ps[i].arrival);
            addSlice(r.gantt, -1, t, nxt);
            t = nxt;
            continue;
        }
        if (ps[pick].start < 0) ps[pick].start = t;
        addSlice(r.gantt, ps[pick].pid, t, t + 1);
        --rem[pick];
        ++t;
        if (rem[pick] == 0) {
            ps[pick].completion = t;
            ++finished;
        }
    }
    r.procs = std::move(ps);
    return r;
}

CpuResult roundRobin(std::vector<Process> ps, int quantum) {
    CpuResult r;
    quantum = std::max(1, quantum);
    const int n = static_cast<int>(ps.size());
    std::vector<int> order(n), rem(n);
    for (int i = 0; i < n; ++i) { order[i] = i; rem[i] = ps[i].burst; }
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        if (ps[a].arrival != ps[b].arrival) return ps[a].arrival < ps[b].arrival;
        return ps[a].pid < ps[b].pid;
    });
    std::deque<int> q;
    int next = 0, finished = 0;
    int t = ps[order[0]].arrival;
    auto admit = [&]() {
        while (next < n && ps[order[next]].arrival <= t) q.push_back(order[next++]);
    };
    admit();
    while (finished < n) {
        if (q.empty()) {  // idle gap
            int a = ps[order[next]].arrival;
            addSlice(r.gantt, -1, t, a);
            t = a;
            admit();
            continue;
        }
        int i = q.front();
        q.pop_front();
        if (ps[i].start < 0) ps[i].start = t;
        int run = std::min(quantum, rem[i]);
        addSlice(r.gantt, ps[i].pid, t, t + run);
        t += run;
        rem[i] -= run;
        admit();  // newcomers go ahead of the preempted process
        if (rem[i] == 0) {
            ps[i].completion = t;
            ++finished;
        } else {
            q.push_back(i);
        }
    }
    r.procs = std::move(ps);
    return r;
}

}  // namespace

const char* cpuAlgoName(CpuAlgo algo, bool preemptivePriority) {
    switch (algo) {
        case CpuAlgo::FCFS: return "FCFS";
        case CpuAlgo::SJF: return "SJF (non-preemptive)";
        case CpuAlgo::SRTF: return "SRTF (preemptive SJF)";
        case CpuAlgo::Priority:
            return preemptivePriority ? "Priority (preemptive)" : "Priority (non-preemptive)";
        case CpuAlgo::RoundRobin: return "Round Robin";
    }
    return "?";
}

CpuResult runCpuScheduling(CpuAlgo algo, std::vector<Process> procs, int quantum,
                           bool preemptivePriority) {
    CpuResult r;
    if (procs.empty()) return r;
    procs = sanitize(std::move(procs));
    switch (algo) {
        case CpuAlgo::FCFS:
            r = nonPreemptive(std::move(procs), [](const Process& p) { return p.arrival; });
            break;
        case CpuAlgo::SJF:
            r = nonPreemptive(std::move(procs), [](const Process& p) { return p.burst; });
            break;
        case CpuAlgo::SRTF:
            r = preemptive(std::move(procs), [](const Process&, int rem) { return rem; });
            break;
        case CpuAlgo::Priority:
            if (preemptivePriority)
                r = preemptive(std::move(procs), [](const Process& p, int) { return p.priority; });
            else
                r = nonPreemptive(std::move(procs), [](const Process& p) { return p.priority; });
            break;
        case CpuAlgo::RoundRobin:
            r = roundRobin(std::move(procs), quantum);
            break;
    }
    finalize(r);
    return r;
}

}  // namespace sro
