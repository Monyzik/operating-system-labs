#include <stdio.h>
#include <stdint.h>
#include <time.h>
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>

#include "include/matrix.h"

static ssize_t Number(const char* text) {
    if (!text || *text < '0' || *text > '9') {
        return -1;
    }
    errno = 0;
    char* end;
    unsigned long long value = strtoull(text, &end, 10);
    if (errno != 0 || *end != '\0' || value > SIZE_MAX) {
        return -1;
    }
    return value;
}

static double Seconds(void) {
    struct timespec time;

    if (clock_gettime(CLOCK_REALTIME, &time) == -1) {
        perror("clock_gettime");
        return -1.0;
    }
    return (double)time.tv_sec + (double)time.tv_nsec / 1e9;
}

int main(int argc, char** argv) {
    freopen("../output.txt", "w", stdout);
    size_t threads = 0, repeats = 0, window = 0, block = 32;
    int option;
    while ((option = getopt(argc, argv, "t:k:w:b:")) != -1) {
        ssize_t value = Number(optarg);

        if (value == -1) {
            fprintf(stderr, "Некорректный параметр запуска.\n");
            return EXIT_FAILURE;
        }

        switch (option) {
            case 't': threads = value;
                break;
            case 'k': repeats = value;
                break;
            case 'w': window = value;
                break;
            case 'b': block = value;
                break;
            default:
                fprintf(stderr, "Некорректный параметр запуска.\n");
                return EXIT_FAILURE;
        }
    }
    if (optind != argc || !threads || !repeats ||
        !window || window % 2 == 0) {
        return EXIT_FAILURE;
    }

    Matrix erosion = Read();

    if (!erosion.data) {
        fprintf(stderr, "Ошибка чтения матрицы.\n");
        return EXIT_FAILURE;
    }

    Matrix dilation = CreateMatrix(erosion.rows, erosion.cols);

    if (!dilation.data) {
        MatrixFree(&erosion);
        fprintf(stderr, "Ошибка создания матрицы.\n");
        return EXIT_FAILURE;
    }

    for (size_t i = 0; i < erosion.rows; i++) {
        for (size_t j = 0; j < erosion.cols; j++) {
            dilation.data[i][j] = erosion.data[i][j];
        }
    }

    fprintf(stderr, "PID: %ld; максимум потоков: %zu\n", (long)getpid(), threads);

    double start = Seconds();
    int success = ApplyFilters(&erosion, &dilation, repeats, window, threads, block);
    double elapsed = Seconds() - start;

    if (success) {
        puts("Эрозия:");
        MatrixPrint(&erosion);

        puts("Наращивание:");
        MatrixPrint(&dilation);

        fprintf(stderr, "Время: %.6f с\n", elapsed);
    } else {
        fprintf(stderr, "Ошибка\n");
    }

    MatrixFree(&erosion);
    MatrixFree(&dilation);

    return success ? EXIT_SUCCESS : EXIT_FAILURE;
}
