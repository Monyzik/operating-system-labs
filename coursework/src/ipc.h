#ifndef COURSE_IPC_H
#define COURSE_IPC_H

#include <signal.h>
#include <stdbool.h>
#include <sys/types.h>

enum { CLIENTS = 32, COMMAND = 96, TEXT = 256 };

typedef struct {
    pid_t pid;
    char request[COMMAND];
    char reply[TEXT];
    char notice[TEXT];
} Slot;

typedef struct {
    pid_t server;
    Slot slots[CLIENTS];
} Shared;

typedef struct {
    int fd;
    Shared *data;
} Channel;

extern volatile sig_atomic_t stopped;
Channel connect_ipc(bool server);
void lock_data(Channel channel);
void unlock_data(Channel channel);
int claim_slot(Channel channel);
bool connected(Channel channel, int index, pid_t pid);
bool server_alive(Channel channel, pid_t pid);
void close_ipc(Channel channel, bool server);
void pause_ms(int ms);

#endif
