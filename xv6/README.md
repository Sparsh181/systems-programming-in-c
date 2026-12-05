# xv6 Kernel Extensions: System Calls & CPU Schedulers

Changes to the **xv6-riscv** teaching kernel: three new system calls, plus a choice of three CPU scheduling policies when the kernel is built.

## What's here

| File | Contents |
|---|---|
| [`xv6_modifications.patch`](xv6_modifications.patch) | All kernel and userland changes (~1,000 lines) to `proc.c`, `proc.h`, `trap.c`, `syscall.c/h`, `sysproc.c`, `sysfile.c`, `user.h`, `usys.pl` and the Makefile |
| [`readcount.c`](readcount.c) | User program that tests `getreadcount()` |
| [`report.md`](report.md) | How each scheduler is implemented, with benchmark output |

## New system calls

| System call | What it does |
|---|---|
| `uint64 getreadcount(void)` | Total bytes read through `read()` since boot (a kernel-wide counter, updated in `sys_read`) |
| `int setnice(int pid, int nice)` | Sets a process's nice value (clamped to −20…19) and its CFS weight |
| `int getprocinfo(int pid, int *rtime, int *wtime, int *ctime)` | Copies a process's run, wait and creation times out to user space; used by the scheduler benchmark |

Adding each one meant changes at every layer: a syscall number, an entry in the dispatch table, the `sys_*` handler that reads arguments with `argint` / `argaddr` and returns results with `copyout`, the user-space stub in `usys.pl`, and the prototype in `user.h`.

## Schedulers

Choose one when building:

```bash
make qemu SCHEDULER=RR     # default
make qemu SCHEDULER=FCFS
make qemu SCHEDULER=CFS
```

| Policy | Implementation |
|---|---|
| **Round Robin** | xv6's default: preempt on every timer tick and move to the next runnable process |
| **FCFS** | Run the runnable process with the earliest creation time (`ctime`); no preemption on timer ticks |
| **CFS** | Track each process's virtual runtime, weighted by the Linux nice-to-weight table (nice 0 → 1024). Always run the process with the smallest `vruntime`. Time slice = 48 ticks ÷ number of runnable processes, minimum 3 ticks. The next process is found by a linear scan, which is fine for xv6's 64-entry process table |

### Benchmark (10 mixed CPU-bound and I/O-bound processes, 1 CPU)

| Scheduler | Avg. turnaround (ticks) | CPU-bound | I/O-bound |
|---|:---:|:---:|:---:|
| FCFS | **57** | **15** | **100** |
| CFS | 64 | 16 | 113 |
| Round Robin | 67 | 29 | 105 |

On this small workload FCFS had the lowest average turnaround. CFS roughly halved the CPU-bound turnaround compared with Round Robin, but it gives up some I/O-bound turnaround in exchange for fairness.

## Applying the patch

The patch is based on the course's version of [xv6-riscv](https://github.com/mit-pdos/xv6-riscv), which differs slightly from upstream, so it may need small manual fixes to apply to the latest upstream. Copy `readcount.c` into `user/` after applying. The Makefile also lists a `schedulertests` benchmark program that is not included here; remove that line from `UPROGS` to build without it.

← Back to [Systems Programming in C](../README.md)
