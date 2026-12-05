# Systems Programming in C

Three low-level systems projects written in C, each covering a different layer of the stack: **user space**, the **kernel**, and the **network**.

![C](https://img.shields.io/badge/C-99-A8B9CC?logo=c&logoColor=white)
![POSIX](https://img.shields.io/badge/API-POSIX-555555)
![xv6](https://img.shields.io/badge/Kernel-xv6%20RISC--V-orange)
![UDP](https://img.shields.io/badge/Networking-UDP%20Sockets-0A66C2)

| Project | Layer | Highlights |
|---|---|---|
| [**Unix Shell**](shell/) | User space | A grammar-based parser, pipes, `<` `>` `>>` redirection, background jobs, job control with process groups (`fg`/`bg`, Ctrl-C/Ctrl-Z), and built-in commands with persistent history |
| [**xv6 Kernel Extensions**](xv6/) | Kernel | Three new system calls (`getreadcount`, `setnice`, `getprocinfo`) and a build-time choice of **Round Robin, FCFS and CFS** schedulers, with a benchmark comparing them |
| [**SHAM Reliable Transport**](networking/) | Network | A TCP-like protocol over UDP: 3-way handshake, sliding window, cumulative ACKs, timeout and fast retransmission, flow control, simulated packet loss, MD5-checked file transfer and chat |

---

## Quick start

```bash
# Shell
cd shell && make && ./shell.out

# Reliable UDP transport (needs libssl-dev)
cd networking && make
./server 9000 0.1 &                                   # 10% simulated packet loss
./client 127.0.0.1 9000 some_file received_file 0.1   # server prints the MD5 when done

# xv6: apply xv6/xv6_modifications.patch to xv6-riscv, then
make qemu SCHEDULER=CFS
```

Each folder has its own README with design details.

---

## Repository layout

```
├── shell/        # Unix shell: src/ (parser, execution, builtins, jobs, signals, history), include/, Makefile
├── xv6/          # kernel patch, readcount test program, scheduler report
└── networking/   # SHAM protocol library, client, server, Makefile
```

---

*Built by Sparsh Bhartia for the Operating Systems & Networks course at IIIT Hyderabad (Monsoon 2025).*
