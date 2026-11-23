#ifndef OPERATING_SYSTEM_LABS_INPUT_H
#define OPERATING_SYSTEM_LABS_INPUT_H

#include <stdbool.h>

typedef struct {
    int number;
    double a;
    double h;
    int x;
} Command;

bool ReadCommand(Command* cmd);

#endif
