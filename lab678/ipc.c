#include "lab678.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct Peer {
    int token;
    void* socket;
    Peer* next;
};

void fail(const char* action) {
    perror(action);
    exit(EXIT_FAILURE);
}

void* grow(void* memory, size_t size) {
    void* next = realloc(memory, size);
    if (!next) fail("realloc");
    return next;
}

long long now_ms(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) < 0) fail("clock_gettime");
    return 1000LL * t.tv_sec + t.tv_nsec / 1000000;
}

void* socket_new(void* ctx, int type) {
    void* s = zmq_socket(ctx, type);
    const int linger = 0;
    if (!s || zmq_setsockopt(s, ZMQ_LINGER, &linger, sizeof linger) < 0)
        fail("ZeroMQ socket");
    return s;
}

static void address(char out[128], const Bus* bus, int token) {
    snprintf(out, 128, "ipc://%s/%d", bus->dir, token);
}

Bus bus_open(const char* dir, int token) {
    Bus bus = {.ctx = zmq_ctx_new(), .dir = dir};
    if (!bus.ctx) fail("zmq_ctx_new");
    bus.in = socket_new(bus.ctx, ZMQ_PULL);
    char loc[128];
    address(loc, &bus, token);
    if (zmq_bind(bus.in, loc) < 0) fail("zmq_bind");
    return bus;
}

void bus_close(Bus* bus) {
    while (bus->out) {
        Peer* peer = bus->out;
        bus->out = peer->next;
        zmq_close(peer->socket);
        free(peer);
    }
    zmq_close(bus->in);
    while (zmq_ctx_term(bus->ctx) < 0 && errno == EINTR) {
    }
}

bool send_to(Bus* bus, int token, zmq_msg_t* msg) {
    Peer* p = bus->out;
    while (p && p->token != token) p = p->next;
    if (!p) {
        char loc[128];
        address(loc, bus, token);
        void* s = socket_new(bus->ctx, ZMQ_PUSH);
        if (zmq_connect(s, loc) < 0) {
            zmq_close(s);
            return false;
        }
        p = grow(NULL, sizeof *p);
        *p = (Peer){token, s, bus->out};
        bus->out = p;
    }
    return zmq_msg_send(msg, p->socket, ZMQ_DONTWAIT) >= 0;
}

void frame(zmq_msg_t* out, Message m) {
    size_t route = (size_t)m.left * sizeof(int);
    if (m.length > SIZE_MAX - sizeof m - route) {
        errno = EOVERFLOW;
        fail("message size");
    }
    if (zmq_msg_init_size(out, sizeof m + m.length + route) < 0)
        fail("zmq_msg_init_size");
    memcpy(zmq_msg_data(out), &m, sizeof m);
}

Message header(zmq_msg_t* in) {
    Message m;
    memcpy(&m, zmq_msg_data(in), sizeof m);
    return m;
}

char* body(zmq_msg_t* in) {
    return (char*)zmq_msg_data(in) + sizeof(Message);
}

bool receive(void* socket, zmq_msg_t* in, int flags) {
    if (zmq_msg_init(in) < 0) fail("zmq_msg_init");
    if (zmq_msg_recv(in, socket, flags) < 0) {
        int error = errno;
        zmq_msg_close(in);
        if (error == EINTR || error == EAGAIN) return false;
        errno = error;
        fail("zmq_msg_recv");
    }
    size_t n = zmq_msg_size(in);
    if (n >= sizeof(Message)) {
        Message m = header(in);
        n -= sizeof m;
        if (m.left >= 0 && m.length <= n && m.text_length <= m.length &&
            (size_t)m.left <= (n - m.length) / sizeof(int))
            return true;
    }
    zmq_msg_close(in);
    errno = EPROTO;
    fail("invalid message");
    return false;
}

int pop_next(zmq_msg_t* in, Message* m) {
    int next;
    --m->left;
    memcpy(&next, body(in) + m->length + (size_t)m->left * sizeof next, sizeof next);
    memcpy(zmq_msg_data(in), m, sizeof *m);
    return next;
}

bool message_to(Bus* bus, int token, Message m) {
    zmq_msg_t msg;
    frame(&msg, m);
    bool sent = send_to(bus, token, &msg);
    zmq_msg_close(&msg);
    return sent;
}
