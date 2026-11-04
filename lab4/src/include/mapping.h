#ifndef OPERATING_SYSTEM_LABS_MAPPING_H
#define OPERATING_SYSTEM_LABS_MAPPING_H

#include <stddef.h>
#include <sys/mman.h>

char* MapFile(int fd, size_t* size);
int UnmapFile(char* data, size_t size);

#endif //OPERATING_SYSTEM_LABS_MAPPING_H
