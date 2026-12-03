#define _POSIX_C_SOURCE 200809L

#include "shared.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int parse_sum(const char *s, float *sum) {
    int count = 0;
    char *end;
    *sum = 0;

    float x = strtof(s, &end);
    while (end != s) {
        if (*end != '\0' && !isspace((unsigned char)*end)) {
            return -1;
        }
        *sum += x;
        count++;
        s = end;
        x = strtof(s, &end);
    }

    while (isspace((unsigned char)*s)) {
        s++;
    }
    if (*s != '\0' || count == 0) {
        return -1;
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s <file> <shm_name>\n", argv[0]);
        return 1;
    }

    int shm_fd = -1;
    shared_t *shm = shared_open(argv[2], &shm_fd);
    if (shm == NULL) {
        return 1;
    }

    int fd = open(argv[1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        perror("child: open");
        shared_close(shm, shm_fd, sizeof(shared_t), NULL);
        return 1;
    }
    fprintf(stderr, "[child pid=%d] открыл файл %s, shm %s\n",
            (int)getpid(), argv[1], argv[2]);

    int exit_code = 0;

    for (;;) {
        while (sem_wait(&shm->cmd_sem) == -1) {
            if (errno == EINTR) {
                continue;
            }
            perror("child: sem_wait cmd");
            exit_code = 1;
            goto done;
        }

        if (shm->done) {
            break;
        }

        float sum;
        if (parse_sum(shm->line, &sum) == 0) {
            if (dprintf(fd, "%g\n", sum) < 0) {
                perror("child: write file");
                snprintf(shm->response, LINE_MAX, "ошибка: запись в файл");
                exit_code = 1;
            } else {
                snprintf(shm->response, LINE_MAX, "сумма = %g", sum);
            }
        } else {
            snprintf(shm->response, LINE_MAX, "ошибка: нужны числа float через пробел");
        }

        if (sem_post(&shm->resp_sem) == -1) {
            perror("child: sem_post resp");
            exit_code = 1;
            break;
        }
        if (exit_code != 0) {
            break;
        }
    }

done:
    if (close(fd) == -1) {
        perror("child: close file");
        exit_code = 1;
    }
    shared_close(shm, shm_fd, sizeof(shared_t), NULL);
    fprintf(stderr, "[child pid=%d] завершаюсь\n", (int)getpid());
    return exit_code;
}
