#include "resource_monitor.hpp"
#include "procfs_resources.h"

#include <cerrno>
#include <system_error>

ResourceSnapshot ResourceMonitor::sample()
{
    ProcfsCpuTimes cpu{};
    ProcfsMemoryInfo memory{};
    if (procfs_read_cpu_times(&cpu) != 0) {
        throw std::system_error(errno, std::generic_category(),
                                "Unable to read CPU statistics");
    }
    if (procfs_read_memory_info(&memory) != 0) {
        throw std::system_error(errno, std::generic_category(),
                                "Unable to read memory statistics");
    }

    ResourceSnapshot result;
    result.memory_total_kb = memory.total_kb;
    result.memory_available_kb = memory.available_kb;

    if (has_previous_cpu_sample_ && cpu.total > previous_total_ &&
        cpu.idle >= previous_idle_) {
        const std::uint64_t total_delta = cpu.total - previous_total_;
        const std::uint64_t idle_delta = cpu.idle - previous_idle_;
        if (idle_delta <= total_delta) {
            result.cpu_usage_percent =
                100.0 * static_cast<double>(total_delta - idle_delta) /
                static_cast<double>(total_delta);
        }
    }

    previous_total_ = cpu.total;
    previous_idle_ = cpu.idle;
    has_previous_cpu_sample_ = true;
    return result;
}
