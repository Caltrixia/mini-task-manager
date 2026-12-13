#define _POSIX_C_SOURCE 200809L

#include "procfs_resources.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int procfs_read_cpu_times(ProcfsCpuTimes *result)
{
    if (result == NULL) {
        errno = EINVAL;
        return -1;
    }

    FILE *file = fopen("/proc/stat", "r");
    if (file == NULL) {
        return -1;
    }

    char *line = NULL;
    size_t capacity = 0;
    ssize_t length = getline(&line, &capacity, file);
    if (length < 0 || strncmp(line, "cpu ", 4) != 0) {
        free(line);
        fclose(file);
        errno = EIO;
        return -1;
    }

    uint64_t values[10] = {0};
    char *cursor = line + 4;
    for (size_t i = 0; i < 10; ++i) {
        while (*cursor == ' ' || *cursor == '\t') {
            ++cursor;
        }
        if (*cursor == '\0' || *cursor == '\n') {
            break;
        }
        errno = 0;
        char *end = NULL;
        unsigned long long value = strtoull(cursor, &end, 10);
        if (errno != 0 || end == cursor) {
            free(line);
            fclose(file);
            errno = EIO;
            return -1;
        }
        values[i] = (uint64_t)value;
        cursor = end;
    }

    int read_error = ferror(file);
    free(line);
    if (fclose(file) != 0 || read_error) {
        return -1;
    }

    uint64_t total = 0;
    for (size_t i = 0; i < 10; ++i) {
        total += values[i];
    }
    result->total = total;
    result->idle = values[3] + values[4];
    return 0;
}

int procfs_read_memory_info(ProcfsMemoryInfo *result)
{
    if (result == NULL) {
        errno = EINVAL;
        return -1;
    }

    FILE *file = fopen("/proc/meminfo", "r");
    if (file == NULL) {
        return -1;
    }

    char *line = NULL;
    size_t capacity = 0;
    int have_total = 0;
    int have_available = 0;
    ProcfsMemoryInfo parsed = {0, 0};
    while (getline(&line, &capacity, file) != -1) {
        unsigned long long value = 0;
        if (sscanf(line, "MemTotal: %llu kB", &value) == 1) {
            parsed.total_kb = (uint64_t)value;
            have_total = 1;
        } else if (sscanf(line, "MemAvailable: %llu kB", &value) == 1) {
            parsed.available_kb = (uint64_t)value;
            have_available = 1;
        }
    }
    int read_error = ferror(file);
    free(line);
    if (fclose(file) != 0 || read_error) {
        return -1;
    }
    if (!have_total || !have_available || parsed.total_kb == 0 ||
        parsed.available_kb > parsed.total_kb) {
        errno = EIO;
        return -1;
    }

    *result = parsed;
    return 0;
}
