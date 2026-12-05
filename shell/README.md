# Unix Shell in C

**A POSIX-style interactive shell written from scratch in C.** It has its own grammar-based parser, pipes, I/O redirection, background jobs, job control with process groups, signal handling, and a set of built-in commands.

![C](https://img.shields.io/badge/C-99-A8B9CC?logo=c&logoColor=white)
![POSIX](https://img.shields.io/badge/API-POSIX-555555)
![Build](https://img.shields.io/badge/build--Werror-clean-brightgreen)

```text
<user@host:~> echo hello | tr a-z A-Z
HELLO
<user@host:~> hop /tmp ; echo one ; echo two
one
two
<user@host:/tmp> sleep 30 &
[1] 186892
<user@host:/tmp> activities
[186892] : sleep 30 - Running
```

---

## Features

| Area | What is supported |
|---|---|
| **Parsing** | A hand-written parser for the grammar `shell_cmd → cmd_group ((; \| &) cmd_group)* &?`, where a command group is a pipeline of commands with redirections. Malformed input is rejected with `Invalid Syntax!` |
| **Execution** | `fork` / `execvp` for external programs, `;` to run commands in sequence, `&` to run them in the background |
| **Pipes** | Pipelines of any length (`a \| b \| c`) built with `pipe()` and `dup2()` |
| **Redirection** | `<` input, `>` overwrite, `>>` append, combinable with pipes |
| **Job control** | Each job gets its own process group. `fg` / `bg` resume jobs with `SIGCONT` and hand over the terminal with `tcsetpgrp()`. Finished background jobs are reported when they exit |
| **Signals** | Ctrl-C (`SIGINT`) and Ctrl-Z (`SIGTSTP`) go to the foreground job, not the shell. Ctrl-D (EOF) logs out cleanly |
| **Prompt** | `<user@host:path>`, with paths under the home directory shown as `~` |

### Built-in commands

| Command | Description |
|---|---|
| `hop [dir …]` | Change directory. Supports `~`, `-` (previous directory) and `..`; several arguments are visited in order |
| `reveal [-a] [-l] [dir]` | List a directory in sorted order; `-a` shows hidden files, `-l` puts one entry per line |
| `log` · `log purge` · `log execute <n>` | Command history (last 15 commands, saved to `.shell_history` in the startup directory); re-run the n-th most recent command |
| `activities` | List the shell's background and stopped jobs with their PIDs and state |
| `ping <pid> <signal>` | Send a signal to a process |
| `fg [job]` · `bg [job]` | Bring a job to the foreground, or resume a stopped job in the background |

---

## Build & run

```bash
make            # gcc -std=c99 -Wall -Wextra -Werror
./shell.out
```

The code compiles with **no warnings** under `-Wall -Wextra -Werror`, using only the C standard library and POSIX.

---

## Code structure

| File | Responsibility |
|---|---|
| [`src/main.c`](src/main.c) | Read–eval loop, Ctrl-D handling |
| [`src/parser.c`](src/parser.c) | Splitting input into tokens and checking it against the grammar |
| [`src/execution.c`](src/execution.c) | Running command groups: fork/exec, pipes, redirections, foreground and background |
| [`src/builtins.c`](src/builtins.c) | `hop`, `reveal`, `log`, `activities`, `ping`, `fg`, `bg` |
| [`src/jobs.c`](src/jobs.c) | Background job table |
| [`src/signals.c`](src/signals.c) | `SIGINT` / `SIGTSTP` handlers |
| [`src/logs.c`](src/logs.c) | Saving and loading history |
| [`src/prompt.c`](src/prompt.c) | Prompt rendering |
| [`include/shell.h`](include/shell.h) | Shared types and limits |

---

## Testing

Tested against the course's automated suite of **125 tests**: it passes **106**. Syntax validation (32/32), pipes, sequential execution, external commands and signal handling all pass. The known gaps are edge cases in `log execute` indexing and some job-control details: `bg` on a stopped job, and "exited abnormally" messages for failing background jobs.

---

← Back to [Systems Programming in C](../README.md)
