#include "game.h"

#include <string.h>
#include <sys/random.h>

bool valid_number(const char *number) {
    if (strlen(number) != DIGITS || number[0] == '0') return false;

    bool used[10] = {false};
    for (int i = 0; i < DIGITS; ++i) {
        int digit = number[i] - '0';
        if (digit < 0 || digit > 9 || used[digit]) return false;
        used[digit] = true;
    }
    return true;
}

bool generate(char secret[DIGITS + 1]) {
    int count = 0;
    while (count < DIGITS) {
        unsigned char byte;
        if (getentropy(&byte, sizeof byte) != 0) return false;
        if (byte >= 250) continue;

        char digit = '0' + byte % 10;
        if (count == 0 && digit == '0') continue;
        if (memchr(secret, digit, count)) continue;
        secret[count++] = digit;
    }
    secret[count] = '\0';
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
