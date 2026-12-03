#define _POSIX_C_SOURCE 200809L

#include "shared.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

shared_t *shared_create(char *name_out, size_t name_size, int *fd_out) {
    snprintf(name_out, name_size, "/lab4_%d", getpid());

    int fd = shm_open(name_out, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (fd == -1) {
        perror("shm_open create");
        return NULL;
    }

    if (ftruncate(fd, (off_t)sizeof(shared_t)) == -1) {
        perror("ftruncate");
        close(fd);
        shm_unlink(name_out);
        return NULL;
    }

    shared_t *shm = mmap(NULL, sizeof(shared_t), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (shm == MAP_FAILED) {
        perror("mmap");
        close(fd);
        shm_unlink(name_out);
        return NULL;
    }

    memset(shm, 0, sizeof(shared_t));

    if (sem_init(&shm->cmd_sem, 1, 0) == -1) {
        perror("sem_init cmd");
        munmap(shm, sizeof(shared_t));
        close(fd);
        shm_unlink(name_out);
        return NULL;
    }
    if (sem_init(&shm->resp_sem, 1, 0) == -1) {
        perror("sem_init resp");
        sem_destroy(&shm->cmd_sem);
        munmap(shm, sizeof(shared_t));
        close(fd);
        shm_unlink(name_out);
        return NULL;
    }

    *fd_out = fd;
    return shm;
}

shared_t *shared_open(const char *name, int *fd_out) {
    int fd = shm_open(name, O_RDWR, 0);
    if (fd == -1) {
        perror("shm_open open");
        return NULL;
    }

    shared_t *shm = mmap(NULL, sizeof(shared_t), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (shm == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return NULL;
    }

    *fd_out = fd;
    return shm;
}

void shared_close(shared_t *shm, int fd, size_t size, const char *unlink_name) {
    if (shm != NULL && shm != MAP_FAILED) {
        if (unlink_name != NULL) {

            if (sem_destroy(&shm->cmd_sem) == -1) {
                perror("sem_destroy cmd");
            }
            if (sem_destroy(&shm->resp_sem) == -1) {
                perror("sem_destroy resp");
            }
        }
        if (munmap(shm, size) == -1) {
            perror("munmap");
        }
    }
    if (fd >= 0 && close(fd) == -1) {
        perror("close shm fd");
    }
    if (unlink_name != NULL && shm_unlink(unlink_name) == -1 && errno != ENOENT) {
        perror("shm_unlink");
    }
}
