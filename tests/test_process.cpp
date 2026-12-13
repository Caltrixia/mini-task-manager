#include "monitor_thread.hpp"
#include "process_manager.hpp"
#include "process_monitor.hpp"
#include "procfs_resources.h"
#include "resource_monitor.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <system_error>
#include <thread>
#include <unistd.h>

TEST(ProcfsTest, ReadsCurrentProcessAndListsIt)
{
    ProcessMonitor monitor;
    const auto current = monitor.getProcessInfo(getpid());

    EXPECT_EQ(current.pid, getpid());
    EXPECT_GT(current.ppid, 0);
    EXPECT_FALSE(current.name.empty());

    const auto processes = monitor.getAllProcesses();
    const auto current_process = std::find_if(
        processes.begin(), processes.end(),
        [](const ProcessInfo& process) { return process.pid == getpid(); });
    EXPECT_NE(current_process, processes.end());
}

TEST(ResourceMonitorTest, ReadsCpuAndMemoryStatistics)
{
    ProcfsCpuTimes cpu{};
    ASSERT_EQ(procfs_read_cpu_times(&cpu), 0);
    EXPECT_GT(cpu.total, 0U);

    ProcfsMemoryInfo memory{};
    ASSERT_EQ(procfs_read_memory_info(&memory), 0);
    EXPECT_GT(memory.total_kb, 0U);
    EXPECT_LE(memory.available_kb, memory.total_kb);

    ResourceMonitor monitor;
    const auto resources = monitor.sample();
    EXPECT_GT(resources.memory_total_kb, 0U);
    EXPECT_LE(resources.memory_available_kb, resources.memory_total_kb);
}

TEST(ProcessManagerTest, LaunchAndWaitReturnsChildExitCode)
{
    ProcessManager manager;
    const pid_t child = manager.launch({"/bin/sh", "-c", "exit 7"});

    EXPECT_GT(child, 0);
    EXPECT_EQ(manager.wait(child), 7);
}

TEST(ProcessManagerTest, ReportsExecError)
{
    ProcessManager manager;

    EXPECT_THROW(
        manager.launch({"/this/command/does/not/exist"}),
        std::system_error);
}

TEST(ProcessManagerTest, RejectsEmptyCommand)
{
    ProcessManager manager;

    EXPECT_THROW(manager.launch({}), std::invalid_argument);
    EXPECT_THROW(manager.launch({""}), std::invalid_argument);
}

TEST(ProcessManagerTest, SignalsChildAndWaitsForTermination)
{
    ProcessManager manager;
    const pid_t child = manager.launch({"/bin/sleep", "10"});

    ASSERT_NO_THROW(manager.sendSignal(child, SIGTERM));
    EXPECT_EQ(manager.wait(child), 128 + SIGTERM);
}

TEST(MonitorThreadTest, PublishesSnapshotAndStopsCleanly)
{
    MonitorThread monitor(std::chrono::milliseconds(20));
    ASSERT_NO_THROW(monitor.start());

    const auto initial = monitor.snapshot();
    EXPECT_TRUE(initial.error.empty());
    EXPECT_FALSE(initial.processes.empty());

    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    ASSERT_NO_THROW(monitor.stop());
    EXPECT_FALSE(monitor.snapshot().processes.empty());
}
