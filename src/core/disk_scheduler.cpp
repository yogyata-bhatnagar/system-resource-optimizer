#include "core/disk_scheduler.h"

#include <algorithm>
#include <cstdlib>

namespace sro {

const char* diskAlgoName(DiskAlgo a) {
    switch (a) {
        case DiskAlgo::FCFS: return "FCFS";
        case DiskAlgo::SSTF: return "SSTF";
        case DiskAlgo::SCAN: return "SCAN";
        case DiskAlgo::CSCAN: return "C-SCAN";
        case DiskAlgo::LOOK: return "LOOK";
    }
    return "?";
}

DiskResult runDiskScheduling(DiskAlgo a, std::vector<int> reqs, int head, int diskSize,
                             bool movingUp) {
    diskSize = std::max(2, diskSize);
    const int endCyl = diskSize - 1;
    head = std::clamp(head, 0, endCyl);
    for (int& c : reqs) c = std::clamp(c, 0, endCyl);

    DiskResult r;
    r.diskSize = diskSize;
    r.requests = static_cast<int>(reqs.size());
    r.path.push_back(head);
    auto visit = [&](int c) { r.path.push_back(c); };

    // Requests on the head's own cylinder go with the side the head is moving towards.
    std::vector<int> left, right;  // left: lower cylinders, right: higher cylinders
    for (int c : reqs) {
        if (c > head || (c == head && movingUp)) right.push_back(c);
        else left.push_back(c);
    }
    std::sort(left.begin(), left.end());
    std::sort(right.begin(), right.end());

    switch (a) {
        case DiskAlgo::FCFS:
            for (int c : reqs) visit(c);
            break;

        case DiskAlgo::SSTF: {
            std::vector<int> pending = reqs;
            int cur = head;
            while (!pending.empty()) {
                size_t best = 0;
                for (size_t i = 1; i < pending.size(); ++i) {
                    int di = std::abs(pending[i] - cur), db = std::abs(pending[best] - cur);
                    if (di < db || (di == db && pending[i] < pending[best])) best = i;
                }
                cur = pending[best];
                visit(cur);
                pending.erase(pending.begin() + static_cast<long>(best));
            }
            break;
        }

        case DiskAlgo::SCAN:
            if (movingUp) {
                for (int c : right) visit(c);
                if (!left.empty()) {
                    if (r.path.back() != endCyl) visit(endCyl);
                    for (auto it = left.rbegin(); it != left.rend(); ++it) visit(*it);
                }
            } else {
                for (auto it = left.rbegin(); it != left.rend(); ++it) visit(*it);
                if (!right.empty()) {
                    if (r.path.back() != 0) visit(0);
                    for (int c : right) visit(c);
                }
            }
            break;

        case DiskAlgo::CSCAN:
            if (movingUp) {
                for (int c : right) visit(c);
                if (!left.empty()) {
                    if (r.path.back() != endCyl) visit(endCyl);
                    visit(0);
                    for (int c : left) visit(c);
                }
            } else {
                for (auto it = left.rbegin(); it != left.rend(); ++it) visit(*it);
                if (!right.empty()) {
                    if (r.path.back() != 0) visit(0);
                    visit(endCyl);
                    for (auto it = right.rbegin(); it != right.rend(); ++it) visit(*it);
                }
            }
            break;

        case DiskAlgo::LOOK:
            if (movingUp) {
                for (int c : right) visit(c);
                for (auto it = left.rbegin(); it != left.rend(); ++it) visit(*it);
            } else {
                for (auto it = left.rbegin(); it != left.rend(); ++it) visit(*it);
                for (int c : right) visit(c);
            }
            break;
    }

    for (size_t i = 1; i < r.path.size(); ++i) r.totalMovement += std::abs(r.path[i] - r.path[i - 1]);
    r.avgSeek = r.requests > 0 ? static_cast<double>(r.totalMovement) / r.requests : 0.0;
    return r;
}

}  // namespace sro
