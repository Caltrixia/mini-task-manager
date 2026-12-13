# Architecture

## Overview

The CLI calls C++ application classes. `ProcessMonitor` adapts records from the
C procfs interface into `ProcessInfo` values. `ResourceMonitor` converts
cumulative CPU counters and memory totals into a resource snapshot.
`MonitorThread` refreshes these values in a worker and publishes synchronized
snapshots.

`ProcessManager` owns process lifecycle operations: it forks, uses `execvp` to
replace the child image, waits for children, and sends signals. A close-on-exec
pipe distinguishes successful execution from a child-side exec error.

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

## Module boundaries

| Module | Responsibility |
| --- | --- |
| `src/system/procfs_reader.c` | Enumerate numeric `/proc` entries and parse `/proc/<pid>/stat` |
| `src/system/procfs_info.c` | Read `/proc/<pid>/status`, `exe`, and `cmdline` |
| `src/system/procfs_resources.c` | Read aggregate CPU counters and memory totals |
| `src/monitor/` | C++ process/resource models and background sampling |
| `src/process/` | C++ process launch, wait, and signal interface |
| `src/main.cpp` | CLI argument handling and output |
| `tests/` | Procfs, resource, and process-lifecycle integration tests |

## Procfs parsing and races

The process name in `/proc/<pid>/stat` is parenthesized and may contain spaces
or parentheses. The parser locates the first opening parenthesis after the PID
and the final closing parenthesis before the state/PPID fields.

Processes can exit between directory enumeration and reading their procfs
files. Enumeration tolerates this normal race by skipping entries that can no
longer be read; directly requesting details reports the error.

## Threading and error handling

The monitor's sampling state is updated by the worker. Published snapshots are
copied under a mutex, and a condition variable enables prompt shutdown without
waiting for a full refresh interval. Errors crossing the worker boundary are
recorded and shown by the CLI.

System-call and procfs failures are surfaced as `std::system_error` by the C++
layer. The C interfaces return `-1` and preserve an `errno` value.

## Design choices

- **C system interface:** low-level procfs parsing and resource reads use small
  C structs/functions; STL ownership and application behavior stay in C++.
- **Snapshots:** metrics are copied into value objects because observed
  processes can disappear or change immediately.
- **Synchronous exec errors:** the child writes `errno` through a close-on-exec
  pipe if `execvp()` fails, preventing a false successful launch.
- **Kernel scheduling:** the application observes and controls processes but
  does not implement a scheduler.
- **No third-party runtime dependencies:** the application uses Linux/POSIX
  APIs and the C/C++ standard libraries.
