#include "lab678.h"
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

#define INPUT_ADDRESS "inproc://input"

enum { TIMEOUT = 1000, MOVE_ACK_GRACE = 100, MAX_TEXT = 100000000 };

typedef struct {
    int id, parent, pending;
    pid_t pid;
    bool used, ready, attached, warned;
    long long last;
} Node;

typedef struct {
    Bus bus;
    const char* program;
    Node* nodes;
    int count, ticket, ack, period, epoch;
} Controller;

static int lookup(const Controller* c, int id) {
    for (int i = 1; i <= c->count; ++i)
        if (c->nodes[i].used && c->nodes[i].id == id) return i;
    return 0;
}

static int successor(const Controller* c, int token) {
    for (int i = 1; i <= c->count; ++i)
        if (c->nodes[i].used && c->nodes[i].parent == token) return i;
    return 0;
}

static bool broken(const Controller* c, int token) {
    for (; token; token = c->nodes[token].parent)
        if (!c->nodes[token].pid) return true;
    return false;
}

static bool route(Controller* c, int token, Message m, const void* data) {
    if (broken(c, token)) return false;

    int* path = grow(NULL, (size_t)c->count * sizeof *path);
    m.token = token;
    for (int i = token; i; i = c->nodes[i].parent)
        path[m.left++] = i;
    int head = path[--m.left];

    zmq_msg_t msg;
    frame(&msg, m);
    if (m.length)
        memcpy(body(&msg), data, m.length);
    memcpy(body(&msg) + m.length, path, (size_t)m.left * sizeof *path);
    free(path);
    bool sent = send_to(&c->bus, head, &msg);
    zmq_msg_close(&msg);
    return sent;
}

static void exec_error(int id, const char* reason) {
    printf("Error:%d: %s\n", id, reason);
}

static void cancel_work(Node* node) {
    while (node->pending > 0) {
        exec_error(node->id, "Node is unavailable");
        --node->pending;
    }
}

static void handle(Controller* c, zmq_msg_t* msg) {
    Message m = header(msg);
    if (m.kind == ACK) {
        if (m.ticket == c->ticket) c->ack = m.ticket;
        return;
    }
    if (m.token < 1 || m.token > c->count) return;
    Node* n = &c->nodes[m.token];
    if (!n->used) return;
    if (m.kind == READY || (m.kind == BEAT && m.ticket == c->epoch)) {
        n->ready = true;
        n->warned = false;
        n->last = now_ms();
    } else if ((m.kind == RESULT || m.kind == FAILED) && n->pending) {
        --n->pending;
        if (m.kind == RESULT) {
            printf("Ok:%d:", n->id);
            fwrite(body(msg), 1, m.length, stdout);
            putchar('\n');
        } else {
            exec_error(n->id, "Node is unavailable");
        }
    }
}

static bool poll_controller(Controller* c, void* input) {
    zmq_pollitem_t sockets[] = {
        {c->bus.in, 0, ZMQ_POLLIN, 0},
        {input, 0, ZMQ_POLLIN, 0}
    };
    if (zmq_poll(sockets, input ? 2 : 1, 5) < 0) {
        if (errno == EINTR) return false;
        fail("zmq_poll");
    }
    zmq_msg_t msg;
    if ((sockets[0].revents & ZMQ_POLLIN) && receive(c->bus.in, &msg, ZMQ_DONTWAIT)) {
        handle(c, &msg);
        zmq_msg_close(&msg);
    }

    long long now = now_ms();
    for (int i = 1; i <= c->count; ++i) {
        Node* n = &c->nodes[i];
        if (n->pid > 0 && waitpid(n->pid, NULL, WNOHANG) == n->pid) n->pid = 0;
        if (c->period && n->used && n->attached && !n->warned &&
            now - n->last >= 4LL * c->period) {
            printf("Heartbit: node %d is unavailable now\n", n->id);
            n->warned = true;
        }
        if (n->pending && broken(c, i)) cancel_work(n);
    }
    return input && (sockets[1].revents & ZMQ_POLLIN);
}

static bool request(Controller* c, int token, int kind, int value) {
    int ticket = ++c->ticket;
    Message m = {.kind = kind, .ticket = ticket, .value = value};
    if (kind == MOVE) m.move_deadline = now_ms() + TIMEOUT;
    if (!route(c, token, m, NULL))
        return false;

    /* Allow an on-time MOVE acknowledgement a little time to return. */
    long long end = kind == MOVE ? m.move_deadline + MOVE_ACK_GRACE : now_ms() + TIMEOUT;
    while (c->ack != ticket && !broken(c, token) && now_ms() < end)
        poll_controller(c, NULL);
    return c->ack == ticket;
}

static void stop(Node* n) {
    if (n->pid <= 0) return;
    kill(n->pid, SIGKILL);
    while (waitpid(n->pid, NULL, 0) < 0 && errno == EINTR) {
    }
    n->pid = 0;
}

static void set_period(Controller* c, int token) {
    route(c, token, (Message){.kind = HEART, .value = c->period, .ticket = c->epoch}, NULL);
}

static void create_node(Controller* c, int id, int parent_id) {
    int parent = lookup(c, parent_id);
    if (id == -1) {
        puts("Error: id -1 is reserved");
        return;
    }
    if (lookup(c, id)) {
        puts("Error: Already exists");
        return;
    }
    if (parent_id != -1 && !parent) {
        puts("Error: Parent not found");
        return;
    }
    if (parent && !request(c, parent, PING, 0)) {
        puts("Error: Parent is unavailable");
        return;
    }

    int child = parent ? successor(c, parent) : 0;
    int token = c->count + 1;
    char own[32], up[32], mode[] = "--worker";
    snprintf(own, sizeof own, "%d", token);
    snprintf(up, sizeof up, "%d", parent);
    char* args[] = {(char*)c->program, mode, (char*)c->bus.dir, own, up, NULL};
    pid_t pid;
    if (posix_spawnp(&pid, c->program, NULL, NULL, args, environ) != 0) {
        puts("Error: Cannot start worker");
        return;
    }

    c->count = token;
    c->nodes = grow(c->nodes, ((size_t)token + 1) * sizeof *c->nodes);
    Node* n = &c->nodes[token];
    *n = (Node){.id = id, .parent = parent, .pid = pid, .used = true};
    long long end = now_ms() + TIMEOUT;
    while (!n->ready && n->pid && now_ms() < end)
        poll_controller(c, NULL);

    if (!n->ready || !n->pid ||
        (child && c->nodes[child].pid && !request(c, child, MOVE, token))) {
        stop(n);
        n->used = false;
        puts("Error: Cannot attach worker");
        return;
    }

    if (child) c->nodes[child].parent = token;
    n->attached = true;
    n->last = now_ms();
    if (c->period) set_period(c, token);
    printf("Ok: %ld\n", (long)pid);
}

static void remove_node(Controller* c, int token) {
    Node* n = &c->nodes[token];
    if (!request(c, token, PING, 0)) {
        puts("Error: Node is unavailable");
        return;
    }
    int child = successor(c, token);
    if (child) {
        if (c->nodes[child].pid && !request(c, child, MOVE, n->parent)) {
            puts("Error: Cannot reconnect successor");
            return;
        }
        c->nodes[child].parent = n->parent;
    }

    stop(n);
    cancel_work(n);
    n->used = false;
    puts("Ok");
}

static bool number(const char* word, int* out) {
    if (!word) return false;
    errno = 0;
    char* end;
    long n = strtol(word, &end, 10);
    if (errno || end == word || *end || n < INT_MIN || n > INT_MAX) return false;
    *out = (int)n;
    return true;
}

static void execute(Controller* c, int token, const char* text, const char* pattern) {
    size_t length = strspn(text, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789");
    int id = c->nodes[token].id;
    if (!*pattern || text[length] || length > MAX_TEXT) {
        exec_error(id, "Invalid text or pattern");
        return;
    }

    Message cmd = {
        .kind = EXEC, .text_length = length,
        .length = length + 1 + strlen(pattern) + 1
    };
    if (!request(c, token, PING, 0) || !route(c, token, cmd, text)) {
        exec_error(id, "Node is unavailable");
        return;
    }
    ++c->nodes[token].pending;
}

static bool command(Controller* c, zmq_msg_t* msg) {
    char* line = body(msg);
    const char* text = line + strlen(line) + 1;
    const char* delim = " \t\v\f\r";
    char* state;
    char* op = strtok_r(line, delim, &state);
    if (!op) return true;
    if (strcmp(op, "exit") == 0) return false;

    int id;
    if (!number(strtok_r(NULL, delim, &state), &id)) {
        puts("Error: Expected a number");
    } else if (strcmp(op, "create") == 0) {
        int parent = -1;
        char* word = strtok_r(NULL, delim, &state);
        if (word && !number(word, &parent)) puts("Error: Expected a number");
        else create_node(c, id, parent);
    } else if (strcmp(op, "heartbit") == 0) {
        if (id <= 0) {
            puts("Error: Expected a positive interval");
            return true;
        }
        c->period = id;
        ++c->epoch;
        long long now = now_ms();
        for (int i = 1; i <= c->count; ++i) {
            Node* n = &c->nodes[i];
            if (!n->used) continue;
            n->last = now;
            n->warned = false;
            set_period(c, i);
        }
        puts("Ok");
    } else {
        int token = lookup(c, id);
        if (!token) {
            if (strcmp(op, "exec") == 0) exec_error(id, "Not found");
            else puts("Error: Not found");
        } else if (strcmp(op, "ping") == 0) {
            int available = request(c, token, PING, 0);
            printf("Ok: %d\n", available);
        } else if (strcmp(op, "remove") == 0) {
            remove_node(c, token);
        } else if (strcmp(op, "exec") == 0) {
            execute(c, token, text, text + strlen(text) + 1);
        } else {
            puts("Error: Unknown command");
        }
    }
    return true;
}

static bool line_read(char** line, size_t* capacity) {
    ssize_t n = getline(line, capacity, stdin);
    if (n < 0) return false;
    while (n && ((*line)[n - 1] == '\n' || (*line)[n - 1] == '\r'))
        (*line)[--n] = '\0';
    return true;
}

static void push_input(void* out, Message m, char* const parts[], int count) {
    zmq_msg_t msg;
    for (int i = 0; i < count; ++i) m.length += strlen(parts[i]) + 1;
    frame(&msg, m);

    char* p = body(&msg);
    for (int i = 0; i < count; ++i) {
        size_t bytes = strlen(parts[i]) + 1;
        memcpy(p, parts[i], bytes);
        p += bytes;
    }
    while (zmq_msg_send(&msg, out, 0) < 0)
        if (errno != EINTR) fail("send input");
    zmq_msg_close(&msg);
}

static void* read_input(void* ctx) {
    void* out = socket_new(ctx, ZMQ_PAIR);
    if (zmq_connect(out, INPUT_ADDRESS) < 0) fail("connect input");

    char* parts[3] = {NULL};
    size_t capacity[3] = {0};
    bool exit_requested = false, incomplete = false;
    while (line_read(&parts[0], &capacity[0])) {
        char op[16] = "";
        sscanf(parts[0], "%15s", op);
        bool exec = strcmp(op, "exec") == 0;
        incomplete = exec && (!line_read(&parts[1], &capacity[1]) ||
            !line_read(&parts[2], &capacity[2]));
        if (incomplete) break;

        push_input(out, (Message){.kind = INPUT}, parts, exec ? 3 : 1);
        exit_requested = strcmp(op, "exit") == 0;
        if (exit_requested) break;
    }
    for (int i = 0; i < 3; ++i) free(parts[i]);

    if (!exit_requested) push_input(out, (Message){.kind = END, .value = incomplete}, NULL, 0);
    while (zmq_recv(out, NULL, 0, 0) < 0)
        if (errno != EINTR) fail("finish input");
    zmq_close(out);
    return NULL;
}

static bool has_work(const Controller* c) {
    for (int i = 1; i <= c->count; ++i)
        if (c->nodes[i].pending) return true;
    return false;
}

static int controller(const char* program) {
    char dir[] = "/tmp/lab678-XXXXXX";
    if (!mkdtemp(dir)) fail("mkdtemp");
    setvbuf(stdout, NULL, _IONBF, 0);

    Controller c = {.bus = bus_open(dir, 0), .program = program};
    void* input = socket_new(c.bus.ctx, ZMQ_PAIR);
    if (zmq_bind(input, INPUT_ADDRESS) < 0) fail("bind input");
    pthread_t thread;
    int error = pthread_create(&thread, NULL, read_input, c.bus.ctx);
    if (error) {
        errno = error;
        fail("pthread_create");
    }

    for (;;) {
        zmq_msg_t msg;
        if (!poll_controller(&c, input) || !receive(input, &msg, ZMQ_DONTWAIT))
            continue;
        Message m = header(&msg);
        bool keep = m.kind == INPUT && command(&c, &msg);
        zmq_msg_close(&msg);
        if (keep) continue;
        if (m.kind == END) {
            if (m.value) puts("Error: Expected text and pattern");
            while (has_work(&c)) poll_controller(&c, NULL);
        }
        break;
    }

    if (zmq_send(input, "", 0, 0) < 0) fail("finish input");
    pthread_join(thread, NULL);
    zmq_close(input);
    for (int i = 1; i <= c.count; ++i) stop(&c.nodes[i]);
    free(c.nodes);
    bus_close(&c.bus);
    for (int i = 0; i <= c.count; ++i) {
        char path[128];
        snprintf(path, sizeof path, "%s/%d", dir, i);
        unlink(path);
    }
    rmdir(dir);
    return 0;
}

int main(int argc, char** argv) {
    if (argc == 1) return controller(argv[0]);
    if (argc == 5 && strcmp(argv[1], "--worker") == 0) {
        worker(argv[2], atoi(argv[3]), atoi(argv[4]));
        return 0;
    }
    return EXIT_FAILURE;
}
