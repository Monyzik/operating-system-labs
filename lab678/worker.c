#include "lab678.h"

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void search(zmq_msg_t* job, zmq_msg_t* reply) {
    Message h = header(job);
    size_t n = h.text_length, result_length;
    if (h.length - n < 2) {
        errno = EPROTO;
        fail("invalid search request");
    }
    size_t m = h.length - n - 2;
    const char *text = body(job), *pattern = text + n + 1;
    char* result = NULL;
    FILE* out = open_memstream(&result, &result_length);
    if (!out) fail("open_memstream");

    bool found = false;
    if (m && m <= n) {
        size_t* prefix = malloc(m * sizeof *prefix);
        if (!prefix) fail("malloc");
        prefix[0] = 0;
        for (size_t i = 1, k = 0; i < m; ++i) {
            while (k && pattern[i] != pattern[k]) k = prefix[k - 1];
            if (pattern[i] == pattern[k]) ++k;
            prefix[i] = k;
        }
        for (size_t i = 0, k = 0; i < n; ++i) {
            while (k && text[i] != pattern[k]) k = prefix[k - 1];
            if (text[i] == pattern[k]) ++k;
            if (k == m) {
                if (fprintf(out, "%s%zu", found ? ";" : "", i + 1 - m) < 0)
                    fail("write matches");
                found = true;
                k = prefix[k - 1];
            }
        }
        free(prefix);
    }
    if (!found && fputs("-1", out) == EOF) fail("write matches");
    if (fclose(out) == EOF) fail("close matches");
    frame(reply, (Message){.kind = RESULT, .token = h.token, .length = result_length});
    memcpy(body(reply), result, result_length);
    free(result);
}

static bool transfer(void* socket, zmq_msg_t* msg, int flags) {
    int sent;
    do {
        sent = zmq_msg_send(msg, socket, flags);
    } while (sent < 0 && zmq_errno() == EINTR);
    if (sent < 0 && zmq_errno() != EAGAIN) fail("zmq_msg_send");
    return sent >= 0;
}

static void* search_loop(void* ctx) {
    void* pair = socket_new(ctx, ZMQ_PAIR);
    if (zmq_connect(pair, "inproc://search") < 0) fail("zmq_connect");
    zmq_msg_t ready;
    frame(&ready, (Message){.kind = READY});
    transfer(pair, &ready, 0);
    zmq_msg_close(&ready);

    for (;;) {
        zmq_msg_t job, reply;
        if (!receive(pair, &job, 0)) continue;
        search(&job, &reply);
        zmq_msg_close(&job);
        transfer(pair, &reply, 0);
        zmq_msg_close(&reply);
    }
    return NULL;
}

void worker(const char* dir, int token, int parent) {
    Bus bus = bus_open(dir, token);
    void* pair = socket_new(bus.ctx, ZMQ_PAIR);
    if (zmq_bind(pair, "inproc://search") < 0) fail("zmq_bind");
    pthread_t thread;
    int error = pthread_create(&thread, NULL, search_loop, bus.ctx);
    if (error) {
        errno = error;
        fail("pthread_create");
    }
    zmq_msg_t msg;
    while (!receive(pair, &msg, 0)) {
    }
    zmq_msg_close(&msg);
    message_to(&bus, parent, (Message){.kind = READY, .token = token});

    int period = 0, epoch = 0;
    long long next_beat = 0;
    zmq_pollitem_t items[] = {{bus.in, 0, ZMQ_POLLIN, 0}, {pair, 0, ZMQ_POLLIN, 0}};
    for (;;) {
        long timeout = -1;
        if (period > 0) {
            long long now = now_ms();
            if (now >= next_beat) {
                message_to(&bus, parent, (Message){.kind = BEAT, .token = token, .ticket = epoch});
                next_beat = now + period;
            }
            timeout = (long)(next_beat - now);
        }
        if (zmq_poll(items, 2, timeout) < 0) {
            if (zmq_errno() == EINTR) continue;
            fail("zmq_poll");
        }
        if ((items[1].revents & ZMQ_POLLIN) && receive(pair, &msg, ZMQ_DONTWAIT)) {
            send_to(&bus, parent, &msg);
            zmq_msg_close(&msg);
        }
        if (!(items[0].revents & ZMQ_POLLIN) || !receive(bus.in, &msg, ZMQ_DONTWAIT))
            continue;

        Message h = header(&msg);
        Message failed = {.kind = FAILED, .token = h.token};
        if (h.kind <= FAILED) {
            send_to(&bus, parent, &msg);
        } else if (h.left > 0) {
            int next = pop_next(&msg, &h);
            if (!send_to(&bus, next, &msg) && h.kind == EXEC) message_to(&bus, parent, failed);
        } else if (h.kind == PING || (h.kind == MOVE && now_ms() < h.move_deadline)) {
            Message ack = {.kind = ACK, .token = token, .ticket = h.ticket};
            if (message_to(&bus, parent, ack) && h.kind == MOVE) parent = h.value;
        } else if (h.kind == HEART) {
            period = h.value;
            epoch = h.ticket;
            next_beat = now_ms();
        } else if (h.kind == EXEC && !transfer(pair, &msg, ZMQ_DONTWAIT)) {
            message_to(&bus, parent, failed);
        }
        zmq_msg_close(&msg);
    }
}
