#include "mapping.h"

#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>

char* MapFile(int fd, size_t* size) {
    struct stat info;

    if (fstat(fd, &info) == -1) {
        perror("fstat");
        return MAP_FAILED;
    }

    if (info.st_size <= 0 || info.st_size > SIZE_MAX) {
        fprintf(stderr, "Недопустимый размер файла\n");
        return MAP_FAILED;
    }

    *size = info.st_size;
    char* data = mmap(NULL, *size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

    if (data == MAP_FAILED) {
        perror("mmap");
    }
    return data;
}

int UnmapFile(char* data, size_t size) {
    if (munmap(data, size) == -1) {
        perror("munmap");
        return -1;
    }
    return 0;
}
