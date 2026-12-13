#ifndef RESOURCE_MONITOR_HPP
#define RESOURCE_MONITOR_HPP

#include <cstdint>
#include <optional>

struct ResourceSnapshot {
    std::optional<double> cpu_usage_percent;
    std::uint64_t memory_total_kb{};
    std::uint64_t memory_available_kb{};
};

class ResourceMonitor {
public:
    ResourceSnapshot sample();

private:
    bool has_previous_cpu_sample_{false};
    std::uint64_t previous_total_{};
    std::uint64_t previous_idle_{};
};

#endif
