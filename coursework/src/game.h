#ifndef COURSE_GAME_H
#define COURSE_GAME_H

#include <stdbool.h>

enum { DIGITS = 4 };

typedef struct {
    int bulls;
    int cows;
} Score;

bool valid_number(const char *number);
bool generate(char secret[DIGITS + 1]);
Score score(const char *secret, const char *guess);

#endif
