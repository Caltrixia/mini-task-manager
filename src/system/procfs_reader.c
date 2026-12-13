#define _POSIX_C_SOURCE 200809L

#include "procfs_reader.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

static int is_numeric_pid(const char *name)
{
    if (name == NULL || *name == '\0') {
        return 0;
    }

    for (const char *p = name; *p != '\0'; ++p) {
        if (!isdigit((unsigned char)*p)) {
            return 0;
        }
    }

    return 1;
}

static int parse_process_stat(
    const char *line,
    ProcessData *result
)
{
    char *end = NULL;

    errno = 0;
    long pid = strtol(line, &end, 10);

    if (errno != 0 || end == line || pid <= 0 ||
        pid > INT_MAX) {
        return -1;
    }

    if (*end != ' ') {
        return -1;
    }

    char *open = strchr(end, '(');
    char *close = strrchr(end, ')');

    if (open == NULL || close == NULL || close <= open) {
        return -1;
    }

    /*
     * Format:
     * PID (comm) state ppid ...
     */
    if (close[1] != ' ' ||
        close[2] == '\0' ||
        close[3] != ' ') {
        return -1;
    }

    char state = close[2];

    errno = 0;
    long ppid = strtol(close + 4, &end, 10);

    if (errno != 0 || end == close + 4 ||
        ppid < 0 || ppid > INT_MAX) {
        return -1;
    }

    size_t name_len = (size_t)(close - open - 1);

    if (name_len >= sizeof(result->name)) {
        name_len = sizeof(result->name) - 1;
    }

    memcpy(result->name, open + 1, name_len);
    result->name[name_len] = '\0';

    result->pid = (pid_t)pid;
    result->ppid = (pid_t)ppid;
    result->state = state;

    return 0;
}

static int read_process(pid_t pid, ProcessData *result)
{
    char path[64];

    snprintf(path, sizeof(path),
             "/proc/%d/stat", (int)pid);

    FILE *file = fopen(path, "r");

    if (file == NULL) {
        return -1;
    }

    char *line = NULL;
    size_t capacity = 0;

    ssize_t length = getline(&line, &capacity, file);

    fclose(file);

    if (length < 0) {
        free(line);
        return -1;
    }

    int status = parse_process_stat(line, result);

    free(line);

    if (status != 0 || result->pid != pid) {
        return -1;
    }

    return 0;
}

int procfs_list_processes(
    ProcessData **processes,
    size_t *count
)
{
    if (processes == NULL || count == NULL) {
        errno = EINVAL;
        return -1;
    }

    *processes = NULL;
    *count = 0;

    DIR *dir = opendir("/proc");

    if (dir == NULL) {
        return -1;
    }

    ProcessData *items = NULL;
    size_t used = 0;

    struct dirent *entry;

    while (1) {
        errno = 0;
        entry = readdir(dir);

        if (entry == NULL) {
            if (errno != 0) {
                int saved_errno = errno;
                free(items);
                closedir(dir);
                errno = saved_errno;
                return -1;
            }

            break;
        }

        if (!is_numeric_pid(entry->d_name)) {
            continue;
        }

        errno = 0;
        char *end = NULL;

        long value = strtol(entry->d_name, &end, 10);

        if (errno != 0 || *end != '\0' ||
            value <= 0 || value > INT_MAX) {
            continue;
        }

        pid_t pid = (pid_t)value;

        ProcessData process;

        if (read_process(pid, &process) != 0) {
            /*
             * Process may have disappeared
             * or access may be denied.
             */
            continue;
        }

        ProcessData *new_items = realloc(
            items,
            (used + 1) * sizeof(ProcessData)
        );

        if (new_items == NULL) {
            int saved_errno = errno;
            free(items);
            closedir(dir);
            errno = saved_errno;
            return -1;
        }

        items = new_items;
        items[used++] = process;
    }

    closedir(dir);

    *processes = items;
    *count = used;

    return 0;
}

void procfs_free_processes(ProcessData *processes)
{
    free(processes);
}