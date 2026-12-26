#include "game.h"
#include "ipc.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

enum { NAME_SIZE = 32, MAX_PLAYERS = 8 };

typedef struct {
    char name[NAME_SIZE];
    char secret[DIGITS + 1];
    int players;
    int capacity;
    bool started;
} Room;

static Room rooms[CLIENTS];
static Room *player_room[CLIENTS];
static Slot *slots;

static Room *find_room(const char *name) {
    for (int i = 0; i < CLIENTS; ++i) {
        Room *room = &rooms[i];
        if (!room->players) continue;
        if (name && strcmp(room->name, name) == 0) return room;
        if (!name && !room->started) return room;
    }
    return NULL;
}

static Room *create_room(const char *name, int capacity) {
    for (int i = 0; i < CLIENTS; ++i) {
        Room *room = &rooms[i];
        if (room->players) continue;
        if (!generate(room->secret)) return NULL;
        snprintf(room->name, sizeof room->name, "%s", name);
        room->capacity = capacity;
        return room;
    }
    return NULL;
}

static void status(const Room *room, char *out) {
    snprintf(out, TEXT, "Комната %s (%d/%d). %s", room->name, room->players, room->capacity,
             room->started ? "Игра идёт. Введите число." : "Ожидание игроков.");
}

static void notify_others(const Room *room, int sender) {
    for (int i = 0; i < CLIENTS; ++i) {
        if (i != sender && player_room[i] == room) status(room, slots[i].notice);
    }
}

static void leave_room(int id) {
    Room *room = player_room[id];
    if (!room) return;

    player_room[id] = NULL;
    --room->players;
    if (room->players == 0) *room = (Room){0};
    else notify_others(room, id);
}

static void finish_game(Room *room, int winner) {
    for (int i = 0; i < CLIENTS; ++i) {
        if (player_room[i] != room) continue;
        player_room[i] = NULL;
        if (i == winner) continue;
        snprintf(slots[i].notice, TEXT, "Игра %s завершена. Победитель PID=%ld. Число %s.",
                 room->name, (long)slots[winner].pid, room->secret);
    }
    *room = (Room){0};
}

static bool valid_capacity(const char *text) {
    return text && strlen(text) == 1 && text[0] >= '2' && text[0] <= '0' + MAX_PLAYERS;
}

static void handle_menu(int id, char *command, char *reply) {
    char *state = NULL;
    const char *action = strtok_r(command, " \t", &state);
    if (!action) {
        snprintf(reply, TEXT, "Введите команду или help.");
        return;
    }
    const char *name = strtok_r(NULL, " \t", &state);
    const char *size = strtok_r(NULL, " \t", &state);
    Room *room;

    if (strcmp(action, "create") == 0) {
        if (!name || strlen(name) >= NAME_SIZE || !valid_capacity(size) ||
            strtok_r(NULL, " \t", &state)) {
            snprintf(reply, TEXT, "Формат: create имя 2–8.");
            return;
        }
        if (find_room(name)) {
            snprintf(reply, TEXT, "Имя уже занято.");
            return;
        }
        room = create_room(name, size[0] - '0');
        if (!room) {
            snprintf(reply, TEXT, "Не удалось создать комнату.");
            return;
        }
    } else if (strcmp(action, "join") == 0 && name && !size) {
        room = find_room(name);
    } else if (strcmp(action, "find") == 0 && !name) {
        room = find_room(NULL);
    } else {
        snprintf(reply, TEXT, "Меню: create имя N | join имя | find | quit");
        return;
    }

    if (!room || room->started) {
        snprintf(reply, TEXT, "Нет подходящей игры.");
        return;
    }
    player_room[id] = room;
    ++room->players;
    room->started = room->players == room->capacity;
    status(room, reply);
    notify_others(room, id);
}

static void handle_game(int id, const char *command, char *reply) {
    Room *room = player_room[id];
    if (strcmp(command, "leave") == 0) {
        leave_room(id);
        snprintf(reply, TEXT, "Вы вышли из комнаты.");
    } else if (strcmp(command, "status") == 0) {
        status(room, reply);
    } else if (!room->started) {
        snprintf(reply, TEXT, "Игра ещё не началась. Дождитесь остальных игроков.");
    } else if (!valid_number(command)) {
        snprintf(reply, TEXT, "Нужно четырёхзначное число без повторов и начального нуля.");
    } else {
        Score result = score(room->secret, command);
        bool won = result.bulls == DIGITS;
        snprintf(reply, TEXT, "%s - быки %d, коровы %d.%s", command, result.bulls,
                 result.cows, won ? " Вы победили!" : "");
        if (won) finish_game(room, id);
    }
}

static void remove_disconnected(Channel channel) {
    for (int i = 0; i < CLIENTS; ++i) {
        if (slots[i].pid && !client_alive(channel, i)) {
            leave_room(i);
            slots[i] = (Slot){0};
        }
    }
}

static void process_requests(void) {
    for (int i = 0; i < CLIENTS; ++i) {
        Slot *slot = &slots[i];
        if (!slot->pid || !slot->request[0]) continue;

        slot->request[COMMAND - 1] = '\0';
        if (player_room[i]) handle_game(i, slot->request, slot->reply);
        else handle_menu(i, slot->request, slot->reply);
        slot->request[0] = '\0';
    }
}

int main(void) {
    Channel channel = connect_ipc(SERVER);
    slots = channel.data->slots;
    printf("Сервер PID=%ld готов. Для остановки нажмите Ctrl+C.\n", (long)getpid());
    fflush(stdout);

    while (!stopped) {
        lock_data(channel);
        remove_disconnected(channel);
        process_requests();
        unlock_data(channel);
        pause_ms(2);
    }

    close_ipc(channel);
    return 0;
}
