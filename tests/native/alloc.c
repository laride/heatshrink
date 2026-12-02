#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#include "heatshrink_decoder.h"
#include "heatshrink_encoder.h"

/* Each free must report the size its allocation was made with. */
#define MAX_LIVE 8
static void *live_ptr[MAX_LIVE];
static size_t live_size[MAX_LIVE];
static size_t live_count;
static size_t total_allocs;

void *test_malloc(size_t size) {
    assert(live_count < MAX_LIVE);
    void *p = malloc(size);
    if (p == NULL) { return NULL; }
    live_ptr[live_count] = p;
    live_size[live_count] = size;
    live_count++;
    total_allocs++;
    return p;
}

void test_free(void *ptr, size_t size) {
    for (size_t i = 0; i < live_count; i++) {
        if (live_ptr[i] == ptr) {
            assert(live_size[i] == size);
            live_count--;
            live_ptr[i] = live_ptr[live_count];
            live_size[i] = live_size[live_count];
            free(ptr);
            return;
        }
    }
    assert(!"freed pointer was not allocated by the hook");
}

int main(void) {
    for (uint8_t w = HEATSHRINK_MIN_WINDOW_BITS; w <= HEATSHRINK_MAX_WINDOW_BITS; w++) {
        for (uint8_t l = HEATSHRINK_MIN_LOOKAHEAD_BITS; l < w; l++) {
            heatshrink_encoder *hse = heatshrink_encoder_alloc(w, l);
            heatshrink_decoder *hsd = heatshrink_decoder_alloc(17, w, l);
            assert(hse != NULL && hsd != NULL);
            heatshrink_encoder_free(hse);
            heatshrink_decoder_free(hsd);
            assert(live_count == 0);
        }
    }
    assert(total_allocs > 0);
    printf("custom allocator hooks passed\n");
    return 0;
}
