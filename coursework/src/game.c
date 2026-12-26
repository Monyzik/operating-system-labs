#include "game.h"

#include <stdlib.h>
#include <string.h>

bool valid_number(const char *s) {
    if (strlen(s) != DIGITS || s[0] == '0') return false;
    for (int i = 0; i < DIGITS; ++i)
        if (s[i] < '0' || s[i] > '9' || strchr(s + i + 1, s[i]))
            return false;
    return true;
}

Score score(const char *secret, const char *guess) {
    Score result = {0};
    for (int i = 0; i < DIGITS; ++i) {
        if (guess[i] == secret[i]) ++result.bulls;
        else if (strchr(secret, guess[i])) ++result.cows;
    }
    return result;
}

void generate(char secret[DIGITS + 1]) {
    char pool[] = "0123456789";
    for (int i = 0; i < DIGITS; ++i) {
        int start = i == 0 ? 1 : i;
        int j = start + rand() % (10 - start);
        secret[i] = pool[j];
        pool[j] = pool[i];
    }
    secret[DIGITS] = '\0';
}
