#ifndef OPERATING_SYSTEM_LABS_QUEUE_H
#define OPERATING_SYSTEM_LABS_QUEUE_H
#include <stddef.h>
#include <pthread.h>

typedef struct {
    size_t row_begin;
    size_t row_end;
    size_t col_begin;
    size_t col_end;
} Task;

typedef struct {
    Task* tasks;
    size_t count;
    size_t next;
    pthread_mutex_t mutex;
} TaskQueue;

int TaskQueueInit(TaskQueue *queue, size_t rows, size_t cols, size_t blocks);

int TaskQueueTake(TaskQueue *queue, Task *task);

void TaskQueueReset(TaskQueue *queue);

void TaskQueueDestroy(TaskQueue *queue);

#endif //OPERATING_SYSTEM_LABS_QUEUE_H
