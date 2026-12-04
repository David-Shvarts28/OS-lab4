#define _POSIX_C_SOURCE 200809L

#include "shared.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t child_died = 0;
static volatile sig_atomic_t stop = 0;

static void on_sigchld(int signo) { // SIGCHLD
    child_died = 1;
}

static void on_stop(int signo) { // SIGINT / SIGTERM (Ctrl+C / kill)
    stop = 1;
}

static int wait_response(shared_t *shm) {
    for (;;) {
        if (sem_trywait(&shm->resp_sem) == 0) {
            return 0;
        }
        if (errno == EINTR) {
            continue;
        }
        if (errno != EAGAIN) {
            perror("parent: sem_trywait resp");
            return -1;
        }
        if (child_died) {
            fprintf(stderr, "parent: child завершился, ответа не будет\n");
            return -1;
        }
        if (stop) {
            return -1;
        }
        struct timespec pause = {0, 10000000L}; // 10 мс
        nanosleep(&pause, NULL);
    }
}

int main(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_sigchld;
    sa.sa_flags = SA_NOCLDSTOP | SA_RESTART;
    if (sigaction(SIGCHLD, &sa, NULL) == -1) {
        perror("sigaction");
        return 1;
    }

    struct sigaction sa_stop;
    memset(&sa_stop, 0, sizeof sa_stop);
    sa_stop.sa_handler = on_stop;
    if (sigaction(SIGINT, &sa_stop, NULL) == -1 || sigaction(SIGTERM, &sa_stop, NULL) == -1) {
        perror("sigaction");
        return 1;
    }

    char *line = NULL;
    size_t cap = 0;
    ssize_t n;

    printf("[parent pid=%d] введите имя файла: ", getpid());
    fflush(stdout);
    n = getline(&line, &cap, stdin);
    if (n > 0 && line[n - 1] == '\n') {
        line[--n] = '\0';
    }
    if (n <= 0) {
        fprintf(stderr, "parent: не введено имя файла\n");
        free(line);
        return 1;
    }

    char shm_name[SHM_NAME_MAX];
    int shm_fd = -1;
    shared_t *shm = shared_create(shm_name, sizeof shm_name, &shm_fd);
    if (shm == NULL) {
        free(line);
        return 1;
    }
    printf("[parent pid=%d] shared memory: %s\n", getpid(), shm_name);

    pid_t pid = fork();
    if (pid == -1) {
        perror("fork");
        shared_close(shm, shm_fd, sizeof(shared_t), shm_name);
        free(line);
        return 1;
    }

    if (pid == 0) {
        execl("./child", "child", line, shm_name, (char *)NULL);
        perror("execl");
        _exit(1);
    }

    printf("[parent pid=%d] создан child pid=%d. Вводите числа, Ctrl+D - выход\n",
           getpid(), (int)pid);

    while (!stop && (n = getline(&line, &cap, stdin)) != -1) {
        if (n > 0 && line[n - 1] == '\n') {
            line[n - 1] = '\0';
            n--;
        }
        if ((size_t)n >= LINE_MAX) {
            fprintf(stderr, "parent: строка слишком длинная\n");
            break;
        }

        memcpy(shm->line, line, (size_t)n + 1);
        shm->done = 0;
        if (sem_post(&shm->cmd_sem) == -1) {
            perror("parent: sem_post cmd");
            break;
        }
        if (wait_response(shm) == -1) {
            break;
        }
        printf("[parent pid=%d] от child: %s\n", getpid(), shm->response);
    }
    if (stop) {
        fprintf(stderr, "parent: получен сигнал завершения\n");
    } else if (ferror(stdin)) {
        perror("parent: read stdin");
    }

    // Ctrl+D, сигнал или ошибка: говорим child, что команд больше не будет
    if (!child_died) {
        shm->done = 1;
        if (sem_post(&shm->cmd_sem) == -1) {
            perror("parent: sem_post done");
        }
    }

    int status;
    if (waitpid(pid, &status, 0) == -1) {
        perror("waitpid");
        shared_close(shm, shm_fd, sizeof(shared_t), shm_name);
        free(line);
        return 1;
    }

    if (WIFEXITED(status)) {
        printf("[parent pid=%d] child завершился с кодом %d\n", getpid(), WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        printf("[parent pid=%d] child убит сигналом %d\n", getpid(), WTERMSIG(status));
    }

    shared_close(shm, shm_fd, sizeof(shared_t), shm_name);
    free(line);
    return 0;
}
