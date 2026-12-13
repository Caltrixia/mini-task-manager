#ifndef PROCESS_MONITOR_HPP
#define PROCESS_MONITOR_HPP

#include <sys/types.h>
#include <cstdint>
#include <string>
#include <vector>

struct ProcessInfo {
    pid_t pid{};
    pid_t ppid{};

    char state{};
    std::string name;

    uid_t uid{};
    unsigned int thread_count{};

    std::uint64_t virtual_memory_kb{};
    std::uint64_t resident_memory_kb{};

    std::string executable;
    std::string command_line;
};

class ProcessMonitor {
public:
    std::vector<ProcessInfo> getAllProcesses();
    ProcessInfo getProcessInfo(pid_t pid);
};

#endif