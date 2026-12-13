#ifndef MONITOR_THREAD_HPP
#define MONITOR_THREAD_HPP

#include "process_monitor.hpp"
#include "resource_monitor.hpp"

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct MonitorSnapshot {
    std::vector<ProcessInfo> processes;
    ResourceSnapshot resources;
    std::string error;
};

class MonitorThread {
public:
    explicit MonitorThread(std::chrono::milliseconds interval);
    ~MonitorThread();

    MonitorThread(const MonitorThread&) = delete;
    MonitorThread& operator=(const MonitorThread&) = delete;

    void start();
    void stop();
    MonitorSnapshot snapshot() const;

private:
    void run();
    void refresh();

    std::chrono::milliseconds interval_;
    ProcessMonitor process_monitor_;
    ResourceMonitor resource_monitor_;
    mutable std::mutex mutex_;
    std::condition_variable condition_;
    MonitorSnapshot snapshot_;
    bool stopping_{false};
    bool started_{false};
    std::thread worker_;
};

#endif
