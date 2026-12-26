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

typedef enum { CLIENT, SERVER } Role;

typedef struct {
    Role role;
    int fd;
    Shared *data;
} Channel;

extern volatile sig_atomic_t stopped;

Channel connect_ipc(Role role);
void close_ipc(Channel channel);
Slot *register_client(Channel channel);
bool server_alive(Channel channel);
bool client_alive(Channel channel, int index);

void lock_data(Channel channel);
void unlock_data(Channel channel);
void pause_ms(int ms);

#endif
