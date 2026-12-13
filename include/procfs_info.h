#ifndef PROCFS_INFO_H
#define PROCFS_INFO_H

#include <sys/types.h>
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    pid_t pid;
    pid_t ppid;

    char state;
    char name[256];

    uid_t uid;
    unsigned int thread_count;

    uint64_t virtual_memory_kb;
    uint64_t resident_memory_kb;

    char executable[4096];
    char command_line[8192];
} ProcessInfoData;

int procfs_read_process_info(
    pid_t pid,
    ProcessInfoData *result
);

#ifdef __cplusplus
}
#endif

#endif