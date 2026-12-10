#ifndef LAB678_H
#define LAB678_H

#include <stdbool.h>
#include <stddef.h>
#include <zmq.h>

enum {READY = 1, BEAT, ACK, RESULT, FAILED, PING, MOVE, HEART, EXEC, INPUT, END};

typedef struct {
    int kind, token, ticket, value, left;
    size_t length, text_length;
    long long move_deadline;
} Message;

typedef struct Peer Peer;
typedef struct {
    void *ctx, *in;
    const char *dir;
    Peer *out;
} Bus;

Bus bus_open(const char *dir, int token);
void bus_close(Bus *bus);
void *socket_new(void *ctx, int type);
bool send_to(Bus *bus, int token, zmq_msg_t *frame);
bool message_to(Bus *bus, int token, Message message);
void frame(zmq_msg_t *out, Message message);
bool receive(void *socket, zmq_msg_t *in, int flags);
Message header(zmq_msg_t *in);
char *body(zmq_msg_t *in);
int pop_next(zmq_msg_t *in, Message *message);
void *grow(void *memory, size_t size);
long long now_ms(void);
void fail(const char *action);
void worker(const char *dir, int token, int parent);

#endif
