#include "monitor_thread.hpp"

#include <stdexcept>
#include <utility>

MonitorThread::MonitorThread(std::chrono::milliseconds interval)
    : interval_(interval)
{
    if (interval_.count() <= 0) {
        throw std::invalid_argument("Monitor interval must be positive");
    }
}

MonitorThread::~MonitorThread()
{
    stop();
}

void MonitorThread::start()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (started_) {
            throw std::logic_error("Monitor thread is already started");
        }
        started_ = true;
    }
    refresh();
    worker_ = std::thread(&MonitorThread::run, this);
}

void MonitorThread::stop()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!started_) {
            return;
        }
        stopping_ = true;
    }
    condition_.notify_all();
    if (worker_.joinable()) {
        worker_.join();
    }
    std::lock_guard<std::mutex> lock(mutex_);
    started_ = false;
}

MonitorSnapshot MonitorThread::snapshot() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return snapshot_;
}

void MonitorThread::refresh()
{
    try {
        auto processes = process_monitor_.getAllProcesses();
        auto resources = resource_monitor_.sample();
        std::lock_guard<std::mutex> lock(mutex_);
        snapshot_.processes = std::move(processes);
        snapshot_.resources = resources;
        snapshot_.error.clear();
    } catch (const std::exception& error) {
        std::lock_guard<std::mutex> lock(mutex_);
        snapshot_.error = error.what();
    }
}

void MonitorThread::run()
{
    std::unique_lock<std::mutex> lock(mutex_);
    while (!condition_.wait_for(lock, interval_, [this] { return stopping_; })) {
        lock.unlock();
        refresh();
        lock.lock();
    }
}
