#include "ipc.h"

#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void menu(void) {
    puts("create test 2  - создать комнату test на двоих (от 2 до 8 игроков)");
    puts("join test      - войти в комнату test");
    puts("find           - найти свободную игру");
    puts("После старта введите четыре разные цифры, например 1234.");
    puts("status — состояние комнаты | leave — выйти в меню");
    puts("help — помощь | quit — завершить клиент");
}

static bool read_command(char *line) {
    struct pollfd input = {.fd = STDIN_FILENO, .events = POLLIN};
    int ready = poll(&input, 1, 50);
    if (ready == 0 || (ready < 0 && errno == EINTR)) return true;
    if (ready < 0) {
        perror("poll");
        return false;
    }

    if (!fgets(line, COMMAND, stdin)) return false;
    if (!strchr(line, '\n') && !feof(stdin)) {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {}
        puts("Слишком длинная команда.");
        line[0] = '\0';
        return true;
    }

    line[strcspn(line, "\r\n")] = '\0';
    if (strcmp(line, "help") == 0) {
        menu();
        line[0] = '\0';
    }
    return strcmp(line, "quit") != 0;
}

int main(void) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    setvbuf(stdin, NULL, _IONBF, 0);

    Channel channel = connect_ipc(CLIENT);
    Slot *slot = register_client(channel);
    printf("Клиент PID=%ld подключён.\n", (long)getpid());
    menu();

    char command[COMMAND] = {0};
    while (!stopped) {
        lock_data(channel);
        if (!server_alive(channel) || slot->pid != getpid()) {
            unlock_data(channel);
            puts("Связь с сервером потеряна.");
            break;
        }
        if (command[0]) {
            snprintf(slot->request, sizeof slot->request, "%s", command);
            command[0] = '\0';
        }

        Slot messages = *slot;
        slot->reply[0] = slot->notice[0] = '\0';
        unlock_data(channel);

        if (messages.reply[0]) puts(messages.reply);
        if (messages.notice[0]) puts(messages.notice);
        if (messages.request[0]) pause_ms(1);
        else if (!read_command(command)) break;
    }

    close_ipc(channel);
    return 0;
}
