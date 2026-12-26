#ifndef COURSE_GAME_H
#define COURSE_GAME_H

#include <stdbool.h>

enum { DIGITS = 4, MAX_PLAYERS = 8, NAME_SIZE = 32 };
typedef struct { int bulls, cows; } Score;
bool valid_number(const char *s);
Score score(const char *secret, const char *guess);
void generate(char secret[DIGITS + 1]);

#endif
