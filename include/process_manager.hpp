#ifndef PROCESS_MANAGER_HPP
#define PROCESS_MANAGER_HPP

#include <sys/types.h>
#include <vector>
#include <string>

class ProcessManager {
public:
    pid_t launch(const std::vector<std::string>& arguments) const;
    int wait(pid_t pid) const;
    void sendSignal(pid_t pid, int signal_number) const;
};

#endif
