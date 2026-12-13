#define _POSIX_C_SOURCE 200809L

#include "procfs_info.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <unistd.h>

static int build_path(char *path, size_t size, pid_t pid, const char *leaf)
{
    int written = snprintf(path, size, "/proc/%d/%s", (int)pid, leaf);
    if (written < 0 || (size_t)written >= size) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return 0;
}

static int parse_status_file(
    const char *path,
    ProcessInfoData *result
)
{
    FILE *file = fopen(path, "r");

    if (file == NULL) {
        return -1;
    }

    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;

    while ((length = getline(&line, &capacity, file)) != -1) {
        (void)length;

        if (strncmp(line, "Name:", 5) == 0) {
            char *value = line + 5;
            while (*value == ' ' || *value == '\t') {
                ++value;
            }
            value[strcspn(value, "\r\n")] = '\0';
            snprintf(result->name, sizeof(result->name), "%s", value);
        }

        else if (strncmp(line, "State:", 6) == 0) {
            (void)sscanf(line + 6, " %c", &result->state);
        }

        else if (strncmp(line, "Pid:", 4) == 0) {
            (void)sscanf(line + 4, "%d", &result->pid);
        }

        else if (strncmp(line, "PPid:", 5) == 0) {
            (void)sscanf(line + 5, "%d", &result->ppid);
        }

        else if (strncmp(line, "Uid:", 4) == 0) {
            unsigned int uid;
            if (sscanf(line + 4, "%u", &uid) == 1) {
                result->uid = (uid_t)uid;
            }
        }

        else if (strncmp(line, "Threads:", 8) == 0) {
            (void)sscanf(line + 8, "%u", &result->thread_count);
        }

        else if (strncmp(line, "VmSize:", 7) == 0) {
            (void)sscanf(line + 7, "%" SCNu64,
                   &result->virtual_memory_kb);
        }

        else if (strncmp(line, "VmRSS:", 6) == 0) {
            (void)sscanf(line + 6, "%" SCNu64,
                   &result->resident_memory_kb);
        }
    }

    int read_error = ferror(file);
    free(line);
    if (fclose(file) != 0 || read_error) {
        return -1;
    }

    return 0;
}

int procfs_read_process_info(pid_t pid, ProcessInfoData *result)
{
    if (pid <= 0 || result == NULL) {
        errno = EINVAL;
        return -1;
    }

    memset(result, 0, sizeof(*result));
    result->pid = pid;

    char path[64];
    if (build_path(path, sizeof(path), pid, "status") != 0 ||
        parse_status_file(path, result) != 0) {
        return -1;
    }
    if (result->pid != pid) {
        errno = ESRCH;
        return -1;
    }

    if (build_path(path, sizeof(path), pid, "exe") == 0) {
        ssize_t length = readlink(path, result->executable,
                                  sizeof(result->executable) - 1);
        if (length >= 0) {
            result->executable[length] = '\0';
        }
    }

    if (build_path(path, sizeof(path), pid, "cmdline") == 0) {
        FILE *file = fopen(path, "r");
        if (file != NULL) {
            size_t length = fread(result->command_line, 1,
                                  sizeof(result->command_line) - 1, file);
            if (ferror(file)) {
                int saved_errno = errno;
                fclose(file);
                errno = saved_errno;
                return -1;
            }
            if (fclose(file) != 0) {
                return -1;
            }
            for (size_t i = 0; i < length; ++i) {
                if (result->command_line[i] == '\0') {
                    result->command_line[i] = ' ';
                }
            }
            while (length > 0 && result->command_line[length - 1] == ' ') {
                --length;
            }
            result->command_line[length] = '\0';
        }
    }

    return 0;
}