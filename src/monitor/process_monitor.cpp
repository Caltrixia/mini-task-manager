#include "process_monitor.hpp"
#include "procfs_reader.h"
#include "procfs_info.h"

#include <cerrno>
#include <system_error>
#include <utility>

std::vector<ProcessInfo> ProcessMonitor::getAllProcesses()
{
    ProcessData* raw_processes = nullptr;
    size_t count = 0;

    if (procfs_list_processes(&raw_processes, &count) != 0) {
        throw std::system_error(errno, std::generic_category(),
                                "Unable to read process list");
    }

    std::vector<ProcessInfo> processes;
    processes.reserve(count);

    for (size_t i = 0; i < count; ++i) {
        ProcessInfo info;
        info.pid = raw_processes[i].pid;
        info.ppid = raw_processes[i].ppid;
        info.state = raw_processes[i].state;
        info.name = raw_processes[i].name;
        processes.push_back(std::move(info));
    }

    procfs_free_processes(raw_processes);
    return processes;
}

ProcessInfo ProcessMonitor::getProcessInfo(pid_t pid)
{
    ProcessInfoData raw{};
    if (procfs_read_process_info(pid, &raw) != 0) {
        throw std::system_error(errno, std::generic_category(),
                                "Unable to read process information");
    }

    ProcessInfo result;
    result.pid = raw.pid;
    result.ppid = raw.ppid;
    result.state = raw.state;
    result.name = raw.name;
    result.uid = raw.uid;
    result.thread_count = raw.thread_count;
    result.virtual_memory_kb = raw.virtual_memory_kb;
    result.resident_memory_kb = raw.resident_memory_kb;
    result.executable = raw.executable;
    result.command_line = raw.command_line;
    return result;
}