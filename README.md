# System Resource Optimizer

CPU scheduling, memory management and disk I/O simulator with performance analysis.
Operating Systems project, Jaypee Institute of Information Technology, Noida.
Written in **C++17** with a **Qt** (Qt6, or Qt5) desktop interface; runs on Linux/Ubuntu.

## Quick start (Ubuntu / Debian)

```bash
./install_deps.sh      # once: g++, cmake, Qt6 dev packages (uses sudo)
./build_and_run.sh     # build, run self-tests, launch the app
```

Manual build:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/sro_tests                      # engine self-tests (no GUI needed)
./build/system_resource_optimizer      # the GUI
```

## What is inside

| Module | Algorithms | Metrics / output |
|---|---|---|
| CPU scheduling | FCFS, SJF, SRTF, Priority (non-preemptive and preemptive), Round Robin | waiting, turnaround and response time, CPU utilization, throughput; Gantt chart |
| Memory allocation | First Fit, Best Fit, Worst Fit (fixed partitions) | utilization, internal / external fragmentation, unallocated processes |
| Paging | FIFO, LRU, Optimal page replacement | page faults, hits, hit / fault ratio, frame-by-frame table |
| Disk I/O | FCFS, SSTF, SCAN, C-SCAN, LOOK | total head movement, average seek, head-path chart |
| Workloads | Web server, Batch processing, Data processing, Storage | reproducible generator (seed) that drives all three modules |
| Analysis | all of the above compared side by side | recommended strategy per module for the chosen workload |
| History | every run is appended to `simulation_history.csv` | viewable and clearable in the History tab |

## Using the app

1. **Workload & Input**: pick a scenario and press *Generate workload* (same seed = same data). Every
   value is editable: the process table, block/process sizes, page reference string, disk requests, head
   position, disk size and direction. Processes can be loaded from / saved to CSV; page references and disk
   requests can be loaded from text files (see `samples/`).
2. **CPU Scheduling / Memory Management / Disk I/O**: choose an algorithm and press *Run*.
3. **Performance Analysis**: runs every algorithm on the current inputs and highlights the recommended one.
4. **History**: shows the CSV log of all runs.

### File formats
* Processes CSV: header `pid,arrival,burst,priority` then one process per line (priority optional, default 1; lower number = more urgent).
* Page references / disk requests: integers separated by spaces, commas or newlines.
* `simulation_history.csv` is written to the directory the app is started from.

## How the recommendation works
* **CPU**: lowest average *response* time for Web Server, *turnaround* for Batch, *waiting* for Data Processing and Storage.
* **Allocation**: fewest unallocated processes, then highest utilization, then least internal fragmentation.
* **Page replacement**: fewest faults among FIFO and LRU. Optimal needs future knowledge, so it is shown as the lower bound only.
* **Disk**: least total head movement (with a starvation warning when SSTF wins).

## Conventions
* C-SCAN's return jump is counted in total head movement. SCAN travels to the disk edge; LOOK does not.
* Memory allocation uses fixed partitions: one process per block. External fragmentation is the free memory in unused blocks when some process could not be placed.
* Ties in CPU selection are broken by arrival time, then PID.

## Project layout
```
src/core/   engines with no Qt dependency (cpu_scheduler, memory_manager, disk_scheduler,
            workloads, analyzer, csv_io)
src/gui/    Qt Widgets interface (MainWindow, Gantt chart, disk-path chart)
tests/      core_tests.cpp - checks results against textbook examples
samples/    example input files
```

## Limitations (compared to a real OS)
- Memory allocation here uses fixed partitions; a real OS typically combines paging with dynamic/variable partitioning.
- CPU burst times are assumed known in advance for SJF/SRTF; real schedulers must estimate them (e.g. with exponential averaging).
- No multi-core/parallel scheduling is modeled — this is a single-CPU simulation.

## Author
Yogyata Bhatnagar— B.Tech CSE, Jaypee Institute of Information Technology (JIIT), Noida (Batch 2024–2028)