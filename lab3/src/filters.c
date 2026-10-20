#include "matrix.h"
#include "queue.h"

#include <pthread.h>
#include <stdlib.h>

typedef struct {
    Matrix* erosion;
    Matrix* dilation;

    Matrix next_erosion;
    Matrix next_dilation;

    TaskQueue queue;
    size_t radius;
} Filter;

static size_t Min(size_t a, size_t b) {
    return a < b ? a : b;
}

static void Swap(Matrix* a, Matrix* b) {
    Matrix tmp = *a;
    *a = *b;
    *b = tmp;
}

static void FilterTask(Filter* filter, const Task* task) {
    size_t rows = filter->erosion->rows;
    size_t cols = filter->erosion->cols;
    size_t radius = filter->radius;
    for (size_t i = task->row_begin; i < task->row_end; i++) {
        for (size_t j = task->col_begin; j < task->col_end; j++) {
            size_t top = i - Min(i, radius);
            size_t left = j - Min(j, radius);
            size_t right = j + Min(radius, cols - j - 1);
            size_t bottom = i + Min(radius, rows - i - 1);

            double minimum = filter->erosion->data[i][j];
            double maximum = filter->dilation->data[i][j];

            for (size_t y = top; y <= bottom; y++) {
                for (size_t x = left; x <= right; x++) {
                    double erosion_value = filter->erosion->data[y][x];
                    double dilation_value = filter->dilation->data[y][x];
                    if (erosion_value < minimum) {
                        minimum = erosion_value;
                    }
                    if (dilation_value > maximum) {
                        maximum = dilation_value;
                    }
                }
            }
            filter->next_erosion.data[i][j] = minimum;
            filter->next_dilation.data[i][j] = maximum;
        }
    }
}

static void* Worker(void* arg) {
    Filter* filter = arg;
    Task task;
    while (TaskQueueTake(&filter->queue, &task)) {
        FilterTask(filter, &task);
    }
    return NULL;
}

static int Run(Filter* filter, size_t threads) {
    pthread_t* workers = calloc(threads, sizeof(pthread_t));

    if (!workers) {
        return 0;
    }
    TaskQueueReset(&filter->queue);
    size_t created = 0;
    int success = 1;
    for (; created + 1 < threads; created++) {
        if (pthread_create(&workers[created], NULL, Worker, filter) != 0) {
            success = 0;
            break;
        }
    }
    if (success) {
        Worker(filter);
    }
    for (size_t i = 0; i < created; i++) {
        pthread_join(workers[i], NULL);
    }
    free(workers);
    return success;
}

int ApplyFilters(Matrix* erosion, Matrix* dilation, size_t repeats, size_t window, size_t threads, size_t block) {
    if (!erosion->data || !dilation->data || !repeats || !threads || !block) {
        return 0;
    }
    Filter filter = (Filter){
        .erosion = erosion,
        .dilation = dilation,
        .next_erosion = CreateMatrix(erosion->rows, erosion->cols),
        .next_dilation = CreateMatrix(dilation->rows, dilation->cols),
        .radius = window / 2
    };
    int good = filter.next_erosion.data && filter.next_dilation.data && TaskQueueInit(
        &filter.queue, erosion->rows, erosion->cols, block);
    int ok = good;
    for (size_t step = 0; ok && step < repeats; step++) {
        ok = Run(&filter, threads);
        if (ok) {
            Swap(&filter.next_erosion, filter.erosion);
            Swap(&filter.next_dilation, filter.dilation);
        }
    }
    if (good) {
        TaskQueueDestroy(&filter.queue);
    }
    MatrixFree(&filter.next_erosion);
    MatrixFree(&filter.next_dilation);
    return ok;
}
