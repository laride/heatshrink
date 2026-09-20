/* Arbitrary/truncated streams: output chunking must not change decoded bytes. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "heatshrink_decoder.h"

static uint32_t rng = 0x38f125ab;
static uint32_t random_word(void) {
    rng = rng * 1664525u + 1013904223u;
    return rng;
}
static uint64_t decode(uint8_t *input, size_t len, unsigned w, unsigned l,
                       size_t chunk, size_t *total) {
    heatshrink_decoder *d = heatshrink_decoder_alloc(1, w, l);
    assert(d);
    uint8_t output[259];
    size_t consumed = 0;
    uint64_t hash = 1469598103934665603ULL;
    *total = 0;
    for (unsigned step = 0; ; ++step) {
        assert(step < 2000000);
        if (consumed < len) {
            size_t accepted;
            assert(heatshrink_decoder_sink(d, input + consumed, len - consumed,
                                           &accepted) >= 0);
            consumed += accepted;
        }
        size_t got;
        output[0] = output[chunk + 1] = 0xa5;
        assert(heatshrink_decoder_poll(d, output + 1, chunk, &got) >= 0);
        assert(got <= chunk);
        assert(output[0] == 0xa5 && output[chunk + 1] == 0xa5);
        for (size_t i = 0; i < got; ++i) hash = (hash ^ output[i + 1]) * 1099511628211ULL;
        *total += got;
        if (consumed == len && heatshrink_decoder_finish(d) == HSDR_FINISH_DONE) break;
    }
    heatshrink_decoder_free(d);
    return hash;
}
int main(void) {
    uint8_t input[64];
    for (unsigned trial = 0; trial < 512; ++trial) {
        unsigned w = 4 + random_word() % 12;
        unsigned l = 3 + random_word() % (w - 3);
        size_t len = random_word() % (sizeof(input) + 1);
        for (size_t i = 0; i < len; ++i) input[i] = random_word() >> 24;
        size_t small, large;
        uint64_t a = decode(input, len, w, l, 1, &small);
        uint64_t b = decode(input, len, w, l, 257, &large);
        assert(small == large && a == b);
    }
    puts("arbitrary/truncated decoder streams passed");
}
