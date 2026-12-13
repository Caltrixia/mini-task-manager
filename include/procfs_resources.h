#ifndef PROCFS_RESOURCES_H
#define PROCFS_RESOURCES_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint64_t total;
    uint64_t idle;
} ProcfsCpuTimes;

typedef struct {
    uint64_t total_kb;
    uint64_t available_kb;
} ProcfsMemoryInfo;

int procfs_read_cpu_times(ProcfsCpuTimes *result);
int procfs_read_memory_info(ProcfsMemoryInfo *result);

#ifdef __cplusplus
}
#endif

#endif
