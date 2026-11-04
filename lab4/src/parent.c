#include "mapping.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>


static pid_t RunChild(const char* program, int fd) {
    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        return -1;
    }

    if (pid == 0) {
        if (dup2(fd, STDIN_FILENO) == -1) {
            perror("dup2");
            _exit(EXIT_FAILURE);
        }

        if (fd != STDIN_FILENO && close(fd) == -1) {
            perror("close");
            _exit(EXIT_FAILURE);
        }

        execl(program, program, NULL);

        perror(program);
        _exit(EXIT_FAILURE);
    }
    return pid;
}

static int WaitChild(pid_t pid) {
    int status;
    pid_t result;

    do {
        result = waitpid(pid, &status, 0);
    } while (result == -1 && errno == EINTR);

    if (result == -1) {
        perror("waitpid");
        return -1;
    }

    if (!WIFEXITED(status) || WEXITSTATUS(status) != EXIT_SUCCESS) {
        fprintf(stderr, "Процесс %d завершился с ошибкой\n", pid);
        return -1;
    }
    return 0;
}

static int Run(int fd, const char* input, size_t size) {
    off_t file_size = size;
    if (file_size <= 0 || file_size != size) {
        fprintf(stderr, "Некорректный размер файла\n");
        return -1;
    }

    if (ftruncate(fd, file_size) == -1) {
        perror("ftruncate");
        return -1;
    }
    size_t mapping_size;
    char* data = MapFile(fd, &mapping_size);

    if (data == MAP_FAILED) {
        return -1;
    }
    memcpy(data, input, size);
    pid_t pid = RunChild(CHILD1_PATH, fd);
    int result = pid == -1 ? -1 : WaitChild(pid);
    if (result == 0) {
        pid = RunChild(CHILD2_PATH, fd);
        result = pid == -1 ? -1 : WaitChild(pid);
    }

    if (result == 0) {
        if (printf("Результат: %s", data) < 0 ||
            fflush(stdout) == EOF) {
            perror("Вывод результата");
            result = -1;
        }
    }
    int unmap_result = UnmapFile(data, mapping_size);
    return result == 0 && unmap_result == 0 ? 0 : -1;
}

int main(void) {
    if (printf("Введите строку:\n") < 0 || fflush(stdout) == EOF) {
        perror("printf");
        return EXIT_FAILURE;
    }
    char* input = NULL;
    size_t capacity = 0;
    ssize_t length = getline(&input, &capacity, stdin);

    if (length == -1) {
        if (feof(stdin)) {
            fprintf(stderr, "Входные данные отсутствуют\n");
        } else {
            perror("getline");
        }
        free(input);
        return EXIT_FAILURE;
    }

    char path[] = "/tmp/lab4-XXXXXX";
    int fd = mkstemp(path);

    if (fd == -1) {
        perror("mkstemp");
        free(input);
        return EXIT_FAILURE;
    }
    int result = 0;
    if (unlink(path) == -1) {
        perror("unlink");
        result = -1;
    }
    if (result == 0) {
        result = Run(fd, input, length + 1);
    }
    free(input);
    if (close(fd) == -1) {
        perror("close");
        result = -1;
    }
    return result == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
