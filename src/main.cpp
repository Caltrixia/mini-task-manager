#include "monitor_thread.hpp"
#include "process_manager.hpp"
#include "process_monitor.hpp"
#include "resource_monitor.hpp"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <csignal>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {

enum class ColorMode {
    Auto,
    Always,
    Never
};

volatile sig_atomic_t interrupted = 0;
bool use_color = false;

constexpr const char* reset_color = "\033[0m";
constexpr const char* bold_cyan = "\033[1;36m";
constexpr const char* dim_color = "\033[2m";
constexpr const char* green_color = "\033[32m";
constexpr const char* yellow_color = "\033[33m";
constexpr const char* red_color = "\033[31m";
constexpr const char* magenta_color = "\033[35m";

std::string colorize(const std::string& value, const char* color)
{
    if (!use_color) {
        return value;
    }
    return std::string(color) + value + reset_color;
}

void printCell(const std::string& value, int width, const char* color)
{
    if (use_color) {
        std::cout << color;
    }
    std::cout << std::left << std::setw(width) << value;
    if (use_color) {
        std::cout << reset_color;
    }
}

const char* processStateColor(char state)
{
    switch (state) {
    case 'R': return green_color;
    case 'S':
    case 'I': return "\033[36m";
    case 'D': return red_color;
    case 'Z': return magenta_color;
    case 'T':
    case 't': return yellow_color;
    default: return reset_color;
    }
}

const char* usageColor(double percent)
{
    if (percent >= 80.0) {
        return red_color;
    }
    if (percent >= 50.0) {
        return yellow_color;
    }
    return green_color;
}

ColorMode parseColorMode(const std::string& option)
{
    if (option == "--color=auto") return ColorMode::Auto;
    if (option == "--color=always") return ColorMode::Always;
    if (option == "--color=never") return ColorMode::Never;
    throw std::invalid_argument(
        "Color option must be --color=auto, --color=always, or --color=never");
}

void configureColor(ColorMode mode)
{
    const char* no_color = std::getenv("NO_COLOR");
    const bool disabled_by_environment =
        no_color != nullptr && no_color[0] != '\0';
    switch (mode) {
    case ColorMode::Always:
        use_color = true;
        break;
    case ColorMode::Never:
        use_color = false;
        break;
    case ColorMode::Auto:
        use_color = isatty(STDOUT_FILENO) && !disabled_by_environment;
        break;
    }
}

void handleInterrupt(int)
{
    interrupted = 1;
}

pid_t parsePid(const char* text)
{
    errno = 0;
    char* end = nullptr;
    long value = std::strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' ||
        value <= 0 || value > std::numeric_limits<pid_t>::max()) {
        throw std::invalid_argument("PID must be a positive integer");
    }
    return static_cast<pid_t>(value);
}

int parseSignal(const char* text)
{
    const std::string name(text);
    if (name == "HUP" || name == "SIGHUP") return SIGHUP;
    if (name == "INT" || name == "SIGINT") return SIGINT;
    if (name == "QUIT" || name == "SIGQUIT") return SIGQUIT;
    if (name == "KILL" || name == "SIGKILL") return SIGKILL;
    if (name == "TERM" || name == "SIGTERM") return SIGTERM;
    if (name == "STOP" || name == "SIGSTOP") return SIGSTOP;
    if (name == "CONT" || name == "SIGCONT") return SIGCONT;

    errno = 0;
    char* end = nullptr;
    long value = std::strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' ||
        value <= 0 || value >= NSIG) {
        throw std::invalid_argument(
            "Signal must be a supported name or a valid signal number");
    }
    return static_cast<int>(value);
}

std::chrono::milliseconds parseInterval(const char* text)
{
    errno = 0;
    char* end = nullptr;
    double seconds = std::strtod(text, &end);
    if (errno != 0 || end == text || *end != '\0' ||
        !std::isfinite(seconds) || seconds <= 0.0 || seconds > 3600.0) {
        throw std::invalid_argument(
            "Interval must be a number greater than 0 and at most 3600 seconds");
    }
    auto interval = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::duration<double>(seconds));
    if (interval.count() == 0) {
        throw std::invalid_argument("Interval must be at least 1 millisecond");
    }
    return interval;
}

void printUsage(std::ostream& output)
{
    output << "Mini Task Manager " << "1.0.0\n"
           << "Usage: mini-task-manager [--color=auto|always|never] <command> ...\n"
           << "Commands:\n"
           << "  mini-task-manager list\n"
           << "  mini-task-manager show <pid>\n"
           << "  mini-task-manager resources\n"
           << "  mini-task-manager monitor [interval-seconds]\n"
           << "  mini-task-manager run <command> [args...]\n"
           << "  mini-task-manager signal <pid> <signal-name|number>\n";
}

void printProcessTable(const std::vector<ProcessInfo>& processes)
{
    printCell("PID", 9, bold_cyan);
    printCell("PPID", 9, bold_cyan);
    printCell("STATE", 7, bold_cyan);
    std::cout << colorize("COMMAND", bold_cyan) << '\n';
    std::cout << std::string(48, '-') << '\n';
    for (const auto& process : processes) {
        printCell(std::to_string(process.pid), 9, dim_color);
        printCell(std::to_string(process.ppid), 9, dim_color);
        printCell(std::string(1, process.state), 7,
                  processStateColor(process.state));
        std::cout << process.name << '\n';
    }
    std::cout << processes.size() << " processes\n";
}

void printResources(const ResourceSnapshot& resources)
{
    const auto used = resources.memory_total_kb - resources.memory_available_kb;
    std::cout << colorize("CPU usage: ", bold_cyan);
    if (resources.cpu_usage_percent) {
        std::ostringstream percentage;
        percentage << std::fixed << std::setprecision(1)
                   << *resources.cpu_usage_percent << '%';
        std::cout << colorize(percentage.str(),
                             usageColor(*resources.cpu_usage_percent));
    } else {
        std::cout << colorize("sampling...", yellow_color);
    }
    const double memory_percent =
        resources.memory_total_kb == 0
            ? 0.0
            : 100.0 * static_cast<double>(used) /
                  static_cast<double>(resources.memory_total_kb);
    std::cout << "\n" << colorize("Memory: ", bold_cyan)
              << colorize(std::to_string(used / 1024) + " MiB used",
                          usageColor(memory_percent))
              << " / "
              << resources.memory_total_kb / 1024 << " MiB total ("
              << resources.memory_available_kb / 1024 << " MiB available)\n";
}

int runList()
{
    ProcessMonitor monitor;
    auto processes = monitor.getAllProcesses();
    std::sort(processes.begin(), processes.end(),
              [](const ProcessInfo& left, const ProcessInfo& right) {
                  return left.pid < right.pid;
              });
    printProcessTable(processes);
    return EXIT_SUCCESS;
}

int runShow(pid_t pid)
{
    ProcessMonitor monitor;
    const ProcessInfo process = monitor.getProcessInfo(pid);
    const auto printDetail = [](const std::string& label,
                                const std::string& value) {
        std::cout << colorize(label, bold_cyan) << value << '\n';
    };
    printDetail("PID:          ", std::to_string(process.pid));
    printDetail("PPID:         ", std::to_string(process.ppid));
    printDetail("Name:         ", process.name);
    printDetail("State:        ",
                colorize(std::string(1, process.state),
                         processStateColor(process.state)));
    printDetail("UID:          ", std::to_string(process.uid));
    printDetail("Threads:      ", std::to_string(process.thread_count));
    printDetail("Virtual size: ",
                std::to_string(process.virtual_memory_kb) + " KiB");
    printDetail("Resident:     ",
                std::to_string(process.resident_memory_kb) + " KiB");
    printDetail("Executable:   ", process.executable);
    printDetail("Command line: ", process.command_line);
    return EXIT_SUCCESS;
}

int runResources()
{
    ResourceMonitor monitor;
    (void)monitor.sample();
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    printResources(monitor.sample());
    return EXIT_SUCCESS;
}

int runMonitor(std::chrono::milliseconds interval)
{
    struct sigaction action{};
    action.sa_handler = handleInterrupt;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, nullptr) != 0) {
        throw std::system_error(errno, std::generic_category(),
                                "Unable to install interrupt handler");
    }

    MonitorThread monitor(interval);
    monitor.start();
    do {
        const MonitorSnapshot current = monitor.snapshot();
        if (isatty(STDOUT_FILENO)) {
            std::cout << "\033[2J\033[H";
        }
        if (!current.error.empty()) {
            std::cerr << "Monitor error: " << current.error << '\n';
        } else {
            printResources(current.resources);
            printProcessTable(current.processes);
        }
        std::cout << "Refreshing every " << std::fixed << std::setprecision(2)
                  << static_cast<double>(interval.count()) / 1000.0
                  << " seconds; press Ctrl-C to stop.\n" << std::flush;
        std::this_thread::sleep_for(interval);
    } while (!interrupted);
    monitor.stop();
    return EXIT_SUCCESS;
}

} // namespace

int main(int argc, char* argv[])
{
    try {
        int command_index = 1;
        ColorMode color_mode = ColorMode::Auto;
        if (argc > 1 && std::string(argv[1]).rfind("--color=", 0) == 0) {
            color_mode = parseColorMode(argv[1]);
            ++command_index;
        }
        configureColor(color_mode);

        if (command_index >= argc) {
            printUsage(std::cerr);
            return EXIT_FAILURE;
        }
        const int command_argc = argc - command_index;
        const std::string command(argv[command_index]);
        if (command == "help" || command == "--help" || command == "-h") {
            printUsage(std::cout);
            return EXIT_SUCCESS;
        }
        if (command == "list" && command_argc == 1) {
            return runList();
        }
        if (command == "show" && command_argc == 2) {
            return runShow(parsePid(argv[command_index + 1]));
        }
        if (command == "resources" && command_argc == 1) {
            return runResources();
        }
        if (command == "monitor" && (command_argc == 1 || command_argc == 2)) {
            return runMonitor(command_argc == 2
                                  ? parseInterval(argv[command_index + 1])
                                  : std::chrono::seconds(2));
        }
        if (command == "run" && command_argc >= 2) {
            std::vector<std::string> arguments;
            for (int i = command_index + 1; i < argc; ++i) {
                arguments.emplace_back(argv[i]);
            }
            ProcessManager manager;
            return manager.wait(manager.launch(arguments));
        }
        if (command == "signal" && command_argc == 3) {
            ProcessManager manager;
            manager.sendSignal(parsePid(argv[command_index + 1]),
                               parseSignal(argv[command_index + 2]));
            std::cout << colorize("Sent signal ", green_color)
                      << argv[command_index + 2] << " to PID "
                      << argv[command_index + 1] << '\n';
            return EXIT_SUCCESS;
        }

        printUsage(std::cerr);
        return EXIT_FAILURE;
    } catch (const std::exception& error) {
        std::cerr << colorize("mini-task-manager: ", red_color)
                  << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
