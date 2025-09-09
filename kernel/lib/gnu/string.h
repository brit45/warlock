#ifndef STRING_H
#define STRING_H

#include "stdint.h"

void *memcpy(void *dst, const void *src, uint32_t len);
int strcmp(const char *s1, const char *s2);
size_t strlen(const char *str);

#endif
