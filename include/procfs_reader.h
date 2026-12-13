#ifndef PROCFS_READER_H
#define PROCFS_READER_H

#include <stddef.h>
#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    pid_t pid;
    pid_t ppid;
    char state;
    char name[256];
} ProcessData;

/*
 * Discover all accessible processes.
 *
 * Returns:
 *   0  - Success
 *  -1  - Fatal error
 *
 * The function allocates the result array.
 * Caller must release it using procfs_free_processes().
 */
int procfs_list_processes(
    ProcessData **processes,
    size_t *count
);

void procfs_free_processes(ProcessData *processes);

#ifdef __cplusplus
}
#endif

#endif // PROCFS_READER_H