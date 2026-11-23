#include "input.h"

#include <stdio.h>

bool ReadCommand(Command* cmd) {
    while (true) {
        int result = scanf("%d", &cmd->number);
        if (result == EOF) {
            return false;
        }

        if (result == 1) {
            switch (cmd->number) {
                case 0:
                    return true;
                case 1:
                    if (scanf("%lf %lf", &cmd->a, &cmd->h) == 2) {
                        return true;
                    }
                    break;
                case 2:
                    if (scanf("%d", &cmd->x) == 1) {
                        return true;
                    }
                    break;
            }
        }

        printf("Допустимые команды: 0, 1 A deltaX, 2 x\n");
        int ch;
        do {
            ch = getchar();
        } while (ch != '\n' && ch != EOF);
    }
}
