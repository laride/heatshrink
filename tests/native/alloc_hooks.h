#ifndef HEATSHRINK_TEST_ALLOC_HOOKS_H
#define HEATSHRINK_TEST_ALLOC_HOOKS_H

#include <stddef.h>

void *test_malloc(size_t size);
void test_free(void *ptr, size_t size);

#define HEATSHRINK_MALLOC(SZ) test_malloc(SZ)
#define HEATSHRINK_FREE(P, SZ) test_free((P), (SZ))

#endif
