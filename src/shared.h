#ifndef SHARED_H
#define SHARED_H

#include <semaphore.h>
#include <stddef.h>

#define LINE_MAX 8192
#define SHM_NAME_MAX 64


typedef struct {
    sem_t cmd_sem;
    sem_t resp_sem;
    int done;
    char line[LINE_MAX];
    char response[LINE_MAX];
} shared_t;

shared_t *shared_create(char *name_out, size_t name_size, int *fd_out);

shared_t *shared_open(const char *name, int *fd_out);

void shared_close(shared_t *shm, int fd, size_t size, const char *unlink_name);

#endif
// mutex