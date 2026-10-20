#include "queue.h"

#include <stdlib.h>

static void FillTask(TaskQueue* queue, size_t rows, size_t cols, size_t block) {
    size_t index = 0;
    size_t row = 0;
    while (row < rows) {
        size_t row_end = rows;
        if (block < rows - row) {
            row_end = row + block;
        }
        size_t col = 0;
        while (col < cols) {
            size_t col_end = cols;
            if (block < cols - col) {
                col_end = col + block;
            }
            queue->tasks[index++] = (Task){row, row_end, col, col_end};
            col = col_end;
        }
        row = row_end;
    }
}

int TaskQueueInit(TaskQueue* queue, size_t rows, size_t cols, size_t block) {
    *queue = (TaskQueue){0};
    if (rows == 0 || cols == 0 || block == 0) {
        return 0;
    }

    size_t block_rows = rows / block + (rows % block != 0);
    size_t block_cols = cols / block + (cols % block != 0);
    queue->count = block_rows * block_cols;
    queue->next = 0;
    queue->tasks = calloc(queue->count, sizeof(*queue->tasks));
    if (!queue->tasks) {
        return 0;
    }
    if (pthread_mutex_init(&queue->mutex, NULL) != 0) {
        free(queue->tasks);
        *queue = (TaskQueue){0};
        return 0;
    }

    FillTask(queue, rows, cols, block);

    return 1;
}

int TaskQueueTake(TaskQueue* queue, Task* task) {
    pthread_mutex_lock(&queue->mutex);
    int ok = queue->next < queue->count;
    if (ok) {
        *task = queue->tasks[queue->next++];
    }
    pthread_mutex_unlock(&queue->mutex);
    return ok;
}

void TaskQueueReset(TaskQueue* queue) {
    pthread_mutex_lock(&queue->mutex);
    queue->next = 0;
    pthread_mutex_unlock(&queue->mutex);
}

void TaskQueueDestroy(TaskQueue* queue) {
    pthread_mutex_destroy(&queue->mutex);
    free(queue->tasks);
    *queue = (TaskQueue){0};
}
