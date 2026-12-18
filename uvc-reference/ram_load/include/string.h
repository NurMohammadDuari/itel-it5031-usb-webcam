/* include/string.h - freestanding string.h for the beacon build only.
 * The Debian arm-none-eabi-gcc package ships without newlib headers;
 * the beacon needs nothing beyond the functions libc_min.c provides.
 * GCC itself supplies <stdint.h>/<stddef.h> in freestanding mode. */
#ifndef BEACON_STRING_H
#define BEACON_STRING_H

#include <stddef.h>

void *memset(void *dst, int c, size_t n);
void *memcpy(void *dst, const void *src, size_t n);
void *memmove(void *dst, const void *src, size_t n);
int   memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);

#endif /* BEACON_STRING_H */
