#ifndef COMMON_H
#define COMMON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool ConvertStringToUI64(const char *str, uint64_t *val);
uint64_t MultModulo(uint64_t a, uint64_t b, uint64_t mod);
void SplitRange(uint64_t begin, uint64_t end, unsigned int parts,
                unsigned int index, uint64_t *first, uint64_t *last);
int SendAll(int fd, const void *buffer, size_t size);
int ReceiveAll(int fd, void *buffer, size_t size);

#endif
