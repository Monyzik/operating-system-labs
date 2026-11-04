#include "mapping.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(void) {
    size_t size;
    char* line = MapFile(STDIN_FILENO, &size);

    if (line == MAP_FAILED) {
        return EXIT_FAILURE;
    }

    for (size_t i = 0; i < size; ++i) {
        line[i] = (char)toupper((unsigned char)line[i]);
    }
    return UnmapFile(line, size) == -1 ? EXIT_FAILURE : EXIT_SUCCESS;
}
