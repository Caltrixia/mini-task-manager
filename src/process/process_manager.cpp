#include "process_manager.hpp"

#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <system_error>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <fcntl.h>

pid_t ProcessManager::launch(const std::vector<std::string>& arguments) const
{
    if (arguments.empty() || arguments.front().empty()) {
        throw std::invalid_argument("A command is required");
    }

    int error_pipe[2];
    if (pipe2(error_pipe, O_CLOEXEC) != 0) {
        throw std::system_error(errno, std::generic_category(),
                                "Unable to create exec status pipe");
    }

    std::vector<char*> argv;
    argv.reserve(arguments.size() + 1);
    for (const std::string& argument : arguments) {
        argv.push_back(const_cast<char*>(argument.c_str()));
    }
    argv.push_back(nullptr);

    const pid_t child = fork();
    if (child < 0) {
        const int error = errno;
        close(error_pipe[0]);
        close(error_pipe[1]);
        throw std::system_error(error, std::generic_category(),
                                "Unable to fork process");
    }

    if (child == 0) {
        close(error_pipe[0]);
        execvp(argv[0], argv.data());
        const int exec_error = errno;
        const char* bytes = reinterpret_cast<const char*>(&exec_error);
        size_t remaining = sizeof(exec_error);
        while (remaining > 0) {
            ssize_t written = write(error_pipe[1], bytes, remaining);
            if (written > 0) {
                bytes += written;
                remaining -= static_cast<size_t>(written);
            } else if (written < 0 && errno == EINTR) {
                continue;
            } else {
                break;
            }
        }
        _exit(127);
    }

    close(error_pipe[1]);
    int exec_error = 0;
    size_t received = 0;
    char* bytes = reinterpret_cast<char*>(&exec_error);
    while (received < sizeof(exec_error)) {
        ssize_t count = read(error_pipe[0], bytes + received,
                             sizeof(exec_error) - received);
        if (count > 0) {
            received += static_cast<size_t>(count);
        } else if (count == 0) {
            break;
        } else if (errno != EINTR) {
            const int error = errno;
            close(error_pipe[0]);
            int status;
            while (waitpid(child, &status, 0) < 0 && errno == EINTR) {}
            throw std::system_error(error, std::generic_category(),
                                    "Unable to read exec status");
        }
    }
    close(error_pipe[0]);

    if (received != 0) {
        int status;
        while (waitpid(child, &status, 0) < 0 && errno == EINTR) {}
        if (received != sizeof(exec_error)) {
            throw std::runtime_error("Child returned an incomplete exec error");
        }
        throw std::system_error(exec_error, std::generic_category(),
                                "Unable to execute " + arguments.front());
    }

    return child;
}

int ProcessManager::wait(pid_t pid) const
{
    if (pid <= 0) {
        throw std::invalid_argument("PID must be positive");
    }
    int status = 0;
    pid_t result;
    do {
        result = waitpid(pid, &status, 0);
    } while (result < 0 && errno == EINTR);
    if (result < 0) {
        throw std::system_error(errno, std::generic_category(),
                                "Unable to wait for process");
    }
    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    if (WIFSIGNALED(status)) {
        return 128 + WTERMSIG(status);
    }
    throw std::runtime_error("Process ended in an unexpected state");
}

void ProcessManager::sendSignal(pid_t pid, int signal_number) const
{
    if (pid <= 0 || signal_number <= 0) {
        throw std::invalid_argument("PID and signal number must be positive");
    }
    if (kill(pid, signal_number) != 0) {
        throw std::system_error(errno, std::generic_category(),
                                "Unable to signal process");
    }
}
