#pragma once
#include <stdlib.h>
#define MALLOC_CAP_SPIRAM 0
#define MALLOC_CAP_8BIT 0
#define MALLOC_CAP_INTERNAL 0
#ifdef COUNT_HEAP
extern int fake_heap_blocks;
void* fake_heap_calloc(size_t count, size_t size);
void fake_heap_free(void* data);
#define heap_caps_malloc(size, caps) fake_heap_calloc(1, size)
#define heap_caps_calloc(count, size, caps) fake_heap_calloc(count, size)
#define heap_caps_free(ptr) fake_heap_free(ptr)
#else
#ifdef LIMIT_HEAP
extern int fake_heap_failures;      // of the next large blocks
#define heap_caps_malloc(size, caps) (((size) > 100000) && (fake_heap_failures > 0) && (fake_heap_failures-- > 0) ? NULL : malloc(size))
#else
#define heap_caps_malloc(size, caps) malloc(size)
#endif
#define heap_caps_calloc(count, size, caps) calloc(count, size)
#define heap_caps_free(ptr) free(ptr)
#endif
#define heap_caps_realloc(ptr, size, caps) realloc(ptr, size)
#define MALLOC_CAP_DMA 0
#define heap_caps_print_heap_info(caps)
