#include "ipc.h"

#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void menu(void) {
    puts("create имя N — создать игру для 2–8 игроков | join имя — войти | find — найти");
    puts("В комнате: 4 разные цифры, первая не ноль | status — состояние | leave — выйти");
    puts("help — помощь | quit — завершить клиент");
}

int main(void) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    setvbuf(stdin, NULL, _IONBF, 0);
    Channel c = connect_ipc(false);
    lock_data(c);
    pid_t server = c.data->server;
    bool alive = server_alive(c, server);
    int i = alive ? claim_slot(c) : -1;
    unlock_data(c);
    if (i < 0) {
        fprintf(stderr, "%s\n", alive ? "Сервер заполнен." : "Сервер недоступен.");
        close_ipc(c, false);
        return 1;
    }
    printf("Клиент PID=%ld подключён к серверу PID=%ld.\n", (long)getpid(), (long)server);
    menu();
    Slot *s = &c.data->slots[i];
    char line[COMMAND] = {0};
    bool pending = false;
    struct pollfd input = {.fd = STDIN_FILENO, .events = POLLIN};
    while (!stopped) {
        lock_data(c);
        if (c.data->server != server || !server_alive(c, server) || s->pid != getpid()) {
            unlock_data(c);
            puts("Связь с сервером потеряна.");
            break;
        }
        if (line[0]) {
            strcpy(s->request, line);
            line[0] = '\0';
            pending = true;
        }
        char reply[TEXT], notice[TEXT];
        memcpy(reply, s->reply, TEXT);
        memcpy(notice, s->notice, TEXT);
        s->reply[0] = s->notice[0] = '\0';
        unlock_data(c);
        if (reply[0]) {
            puts(reply);
            pending = false;
        }
        if (notice[0]) puts(notice);
        if (pending) {
            pause_ms(1);
            continue;
        }
        int ready = poll(&input, 1, 50);
        if (ready < 0 && errno == EINTR) continue;
        if (ready < 0) {
            perror("poll");
            break;
        }
        if (!ready) continue;
        if (!fgets(line, sizeof line, stdin)) break;
        if (!strchr(line, '\n') && !feof(stdin)) {
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF) {}
            puts("Слишком длинная команда.");
            line[0] = '\0';
            continue;
        }
        line[strcspn(line, "\r\n")] = '\0';
        if (!strcmp(line, "quit")) break;
        if (!strcmp(line, "help")) {
            menu();
            line[0] = '\0';
        }
    }
    close_ipc(c, false);
    return 0;
}
