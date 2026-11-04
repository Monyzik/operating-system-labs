#include "mapping.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(void) {
    size_t size;
    char* line = MapFile(STDIN_FILENO, &size);

    if (line == MAP_FAILED) {
        return EXIT_FAILURE;
    }

    size_t length = 0;
    for (size_t i = 0; i < size - 1; ++i) {
        if (line[i] == ' ' && length > 0 && line[length - 1] == ' ') {
            continue;
        }
        line[length++] = line[i];
    }

    line[length] = '\0';

    return UnmapFile(line, size) == -1 ? EXIT_FAILURE : EXIT_SUCCESS;
}
