# Implementation Explanation
### 1. Round Robin (Default)

The default scheduler in xv6 is a simple Round Robin scheduler that allocates a fixed time slice to each process before moving to the next process in the queue. In our implementation:

Time is divided into fixed-length time slices
When a process uses its entire time slice, it is moved to the back of the ready queue
This approach ensures fairness by giving each process equal opportunity to run
Implementation required minimal changes to the existing xv6 scheduler code

### 2. First-Come, First-Served (FCFS)
For the FCFS scheduling policy implementation:

Processes are executed in the order they arrive in the ready queue
Once a process starts executing, it continues until it completes or blocks for I/O
No preemption occurs based on time slices
Implementation required:
Disabling timer interrupts for running processes
Maintaining arrival time for each process
Selecting the process with the earliest arrival time when scheduling

### 3. Completely Fair Scheduler (CFS)
The CFS implementation was more complex:

Used a virtual runtime (vruntime) to track process execution time
Processes with the smallest vruntime are selected to run next
Implemented dynamic time slices based on nice values and process count
Added process weight calculations based on nice values
Selected the next process with a linear scan of the process table for the smallest vruntime (simple and fast enough for xv6's 64-process table; a red-black tree, as in Linux, would make this O(log n))
Performance Comparison
To compare the performance of these three scheduling policies, we set up a benchmark with multiple processes with varying CPU and I/O requirements and measured their waiting and turnaround times. All tests were performed with processes restricted to a single CPU core.

SUMMARY STATISTICS:
-------------------
Overall Averages:
  Average Wait Time:       64 ticks
  Average Running Time:    0 ticks
  Average Turnaround Time: 64 ticks

CPU-bound Process Averages:
  Average Wait Time:       16 ticks
  Average Running Time:    0 ticks
  Average Turnaround Time: 16 ticks

IO-bound Process Averages:
  Average Wait Time:       113 ticks
  Average Running Time:    0 ticks
  Average Turnaround Time: 113 ticks

Performance Metrics:
  CPU Utilization: 0%
  Throughput: 10 processes completed


This is for CFS

SUMMARY STATISTICS:
-------------------
Overall Averages:
  Average Wait Time:       57 ticks
  Average Running Time:    0 ticks
  Average Turnaround Time: 57 ticks

CPU-bound Process Averages:
  Average Wait Time:       15 ticks
  Average Running Time:    0 ticks
  Average Turnaround Time: 15 ticks

IO-bound Process Averages:
  Average Wait Time:       100 ticks
  Average Running Time:    0 ticks
  Average Turnaround Time: 100 ticks

Performance Metrics:
  CPU Utilization: 0%
  Throughput: 10 processes completed

This is for FCFS

SUMMARY STATISTICS:
-------------------
Overall Averages:
  Average Wait Time:       67 ticks
  Average Running Time:    0 ticks
  Average Turnaround Time: 67 ticks

CPU-bound Process Averages:
  Average Wait Time:       29 ticks
  Average Running Time:    0 ticks
  Average Turnaround Time: 29 ticks

IO-bound Process Averages:
  Average Wait Time:       105 ticks
  Average Running Time:    0 ticks
  Average Turnaround Time: 105 ticks

Performance Metrics:
  CPU Utilization: 0%
  Throughput: 10 processes completed

This is for RR

This performance comparison highlights the trade-offs between simplicity (FCFS), fairness (Round Robin), and efficiency (CFS) in operating system scheduling policies.