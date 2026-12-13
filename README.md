# Mini Task Manager

[![Linux](https://img.shields.io/badge/platform-Linux-20232A?logo=linux&logoColor=white)](https://www.kernel.org/)
[![C11](https://img.shields.io/badge/C-C11-A8B9CC?logo=c&logoColor=white)](https://en.cppreference.com/w/c/11)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)](https://isocpp.org/)
[![CMake](https://img.shields.io/badge/CMake-3.16%2B-064F8C?logo=cmake&logoColor=white)](https://cmake.org/)
[![CI](https://img.shields.io/badge/CI-Ubuntu%20%7C%20GoogleTest%20%2B%20CTest-2088FF?logo=githubactions&logoColor=white)](.github/workflows/ci.yml)

A Linux system-programming project demonstrating **process lifecycle
management, procfs inspection, POSIX IPC, multithreading, synchronization, and
resource monitoring** using C11 and C++17.

Linux remains responsible for scheduling. This application observes and
controls processes; it does not implement its own scheduler.

## Demo

**Process listing, details, and system resources**

![Exact process-list, process-details, and resource commands with their captured output](assets/demo-process-inspection.svg)

**Repeated live-monitor samples**

![Exact monitor command and repeated CPU readings](assets/demo-monitoring.svg)

**Child launch/wait, exec failure, and signal control**

![Exact process-control commands with their captured output](assets/demo-process-control.svg)

## Engineering highlights

| Area | Implementation |
| --- | --- |
| Process inspection | Parse `/proc/<pid>/stat`, `status`, `cmdline`, and `exe`; handle process exit races |
| Process lifecycle | `fork`, `execvp`, `waitpid`, signal delivery, and exec-error reporting over a close-on-exec pipe |
| Resource monitoring | CPU deltas from `/proc/stat`; memory totals from `/proc/meminfo` |
| Concurrency | Background `std::thread`, mutex-protected snapshots, condition-variable shutdown |
| C/C++ boundary | C11 procfs/resource APIs with a C++17 application layer |
| Quality | GoogleTest registered with CTest, optional ASan/UBSan, Ubuntu GitHub Actions |

## Architecture

```mermaid
flowchart LR
    User[User / CLI] --> App[Application layer - C++17]
    App --> PM[ProcessManager]
    App --> Monitor[MonitorThread]
    App --> Repo[ProcessMonitor]
    App --> Resource[ResourceMonitor]
    Monitor --> Repo
    Monitor --> Resource
    Repo --> ProcC[Process procfs API - C11]
    Resource --> ResourceC[Resource procfs API - C11]
    ProcC --> Proc[/proc process files/]
    ResourceC --> Sys[/proc/stat and /proc/meminfo/]
    PM --> Kernel[Linux process and signal APIs]
    Proc --> Kernel
    Sys --> Kernel
```

## Quick start

**Target:** Linux with procfs (Ubuntu or Ubuntu under WSL2 recommended).
Requires CMake 3.16+ and a C11/C++17 compiler.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

```sh
./build/mini-task-manager list
./build/mini-task-manager show "$$"
./build/mini-task-manager resources
./build/mini-task-manager monitor 1
./build/mini-task-manager run sleep 2
```

Use `./build/mini-task-manager --help` for all commands. `list` shows PID,
PPID, process state, and name; `show` adds UID, threads, memory, executable,
and command line. `resources` reports system-wide CPU and memory. `monitor`
refreshes every two seconds by default; press Ctrl-C to stop. `run` starts a
program and waits for it, returning its exit status. Arguments go directly to
the program (shell operators require an explicit `sh -c`). `signal` follows
Linux permissions; use `signal <PID> TERM` for a graceful shutdown request
before resorting to `KILL`.

Colors are automatic for terminals; override with `--color=always|never|auto`.
A non-empty `NO_COLOR` disables automatic colors.

## Testing

GoogleTest covers procfs inspection, resource reads, process launch/exec
errors, wait and signal behavior, and background monitoring. CMake fetches
GoogleTest v1.15.2 when tests are enabled.

```sh
ctest --test-dir build --output-on-failure
cmake -S . -B build-asan -DMTM_ENABLE_SANITIZERS=ON
cmake --build build-asan --parallel
ctest --test-dir build-asan --output-on-failure
```

The GitHub Actions workflow runs the release build and tests on Ubuntu.

## Roadmap

- **Implemented:** procfs process listing/details, process launch/wait/signals,
  CPU/RAM sampling, concurrent refresh, CLI, GoogleTest/CTest, and Ubuntu CI.
- **Next:** interactive TUI, process sorting/filtering, and per-process CPU
  utilization.
- **Later:** profiling and packaging/release automation.

## Platform note

This is Linux-specific software: it depends on `/proc` and Linux process APIs.
It is not intended to run natively on macOS or Windows. WSL2 is supported
through its Linux environment.
