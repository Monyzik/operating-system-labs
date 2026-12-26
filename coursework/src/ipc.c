#include "ipc.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

enum { SERVER_LOCK = 0, DATA_LOCK = 1, FIRST_CLIENT_LOCK = 2 };
static char path[64];
volatile sig_atomic_t stopped;

static void stop(int sig) {
    (void)sig;
    stopped = 1;
}

static void fail(const char *action) {
    perror(action);
    exit(EXIT_FAILURE);
}

static int file_lock(int fd, int offset, short type, int cmd) {
    struct flock range = {.l_type = type, .l_whence = SEEK_SET,
                          .l_start = offset, .l_len = 1};
    while (fcntl(fd, cmd, &range) == -1) {
        if (errno == EINTR) continue;
        if (cmd == F_SETLK && (errno == EAGAIN || errno == EACCES)) return -1;
        fail("fcntl");
    }
    if (cmd != F_GETLK || range.l_type == F_UNLCK) return 0;
    return range.l_pid;
}

void lock_data(Channel c) {
    file_lock(c.fd, DATA_LOCK, F_WRLCK, F_SETLKW);
}

void unlock_data(Channel c) {
    file_lock(c.fd, DATA_LOCK, F_UNLCK, F_SETLKW);
}

bool server_alive(Channel c) {
    pid_t server = c.data->server;
    return server > 0 && file_lock(c.fd, SERVER_LOCK, F_WRLCK, F_GETLK) == server;
}

bool client_alive(Channel c, int index) {
    int offset = FIRST_CLIENT_LOCK + index;
    return file_lock(c.fd, offset, F_WRLCK, F_GETLK) == c.data->slots[index].pid;
}

Slot *register_client(Channel c) {
    lock_data(c);
    if (!server_alive(c)) {
        fprintf(stderr, "Сервер недоступен.\n");
        exit(EXIT_FAILURE);
    }
    for (int i = 0; i < CLIENTS; ++i) {
        Slot *slot = &c.data->slots[i];
        if (slot->pid != 0) continue;
        if (file_lock(c.fd, FIRST_CLIENT_LOCK + i, F_WRLCK, F_SETLK) < 0) continue;
        *slot = (Slot){.pid = getpid()};
        unlock_data(c);
        return slot;
    }
    fprintf(stderr, "Сервер заполнен.\n");
    exit(EXIT_FAILURE);
}

static void prepare_file(int fd, bool server) {
    struct stat st;
    if (fstat(fd, &st) < 0) fail("fstat");
    if (!S_ISREG(st.st_mode) || st.st_uid != getuid() || st.st_nlink != 1 ||
        (st.st_mode & 077) || (st.st_size && st.st_size != sizeof(Shared))) {
        fprintf(stderr, "Недопустимый файл обмена %s\n", path);
        exit(EXIT_FAILURE);
    }
    if (server) {
        if (file_lock(fd, SERVER_LOCK, F_WRLCK, F_SETLK) < 0) {
            fprintf(stderr, "Сервер уже запущен\n");
            exit(EXIT_FAILURE);
        }
        if (ftruncate(fd, sizeof(Shared)) < 0) fail("ftruncate");
    } else if (st.st_size != sizeof(Shared)) {
        fprintf(stderr, "Сервер ещё не готов\n");
        exit(EXIT_FAILURE);
    }
}

Channel connect_ipc(Role role) {
    bool server = role == SERVER;
    struct sigaction action = {.sa_handler = stop};
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) || sigaction(SIGTERM, &action, NULL))
        fail("sigaction");

    snprintf(path, sizeof path, ".bulls-%lu.ipc", (unsigned long)getuid());
    int fd = open(path, O_RDWR | O_NOFOLLOW | (server ? O_CREAT : 0), 0600);
    if (fd < 0) fail(server ? "open" : "Сначала запустите сервер в этом же каталоге");
    Channel c = {.role = role, .fd = fd};
    lock_data(c);

    prepare_file(fd, server);

    c.data = mmap(NULL, sizeof(Shared), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (c.data == MAP_FAILED) fail("mmap");
    if (server) *c.data = (Shared){.server = getpid()};
    unlock_data(c);
    return c;
}

void close_ipc(Channel c) {
    if (c.role == SERVER) {
        lock_data(c);
        c.data->server = 0;
        if (unlink(path) < 0) perror("unlink");
    }
    if (munmap(c.data, sizeof(Shared)) < 0) perror("munmap");
    if (close(c.fd) < 0) perror("close");
}

void pause_ms(int ms) {
    struct timespec delay = {.tv_nsec = ms * 1000000L};
    nanosleep(&delay, NULL);
}
