#include "contract.h"
#include "input.h"

#include <stdio.h>

int main(void) {
    Command cmd;
    while (ReadCommand(&cmd)) {
        switch (cmd.number) {
            case 0:
                fputs("Переключение доступно во второй программе\n", stderr);
                break;
            case 1:
                printf("%.8f\n", Derivative(cmd.a, cmd.h));
                break;
            case 2:
                printf("%.8f\n", E(cmd.x));
                break;
        }
    }

    return ferror(stdin) != 0;
}
