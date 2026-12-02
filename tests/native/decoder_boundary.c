#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "heatshrink_decoder.h"

/* Build streams independently of the encoder, including references into
 * zero-initialized history and physically overlapping ring-buffer spans. */
static uint8_t packed[65536];
static uint8_t expected[262144];
static size_t bit_count, expected_size;

static void bits(unsigned value, unsigned count) {
    while (count != 0) {
        assert(bit_count / 8 < sizeof(packed));
        packed[bit_count / 8] |= ((value >> --count) & 1u) << (7 - bit_count % 8);
        ++bit_count;
    }
}

static void literal(uint8_t value) {
    bits(1, 1);
    bits(value, 8);
    assert(expected_size < sizeof(expected));
    expected[expected_size++] = value;
}

static void reference(unsigned distance, unsigned length, unsigned w, unsigned l) {
    bits(0, 1);
    bits(distance - 1, w);
    bits(length - 1, l);
    while (length-- != 0) {
        assert(expected_size < sizeof(expected));
        uint8_t value = expected_size < distance ? 0 : expected[expected_size - distance];
        expected[expected_size++] = value;
    }
}

static void make_stream(unsigned w, unsigned l) {
    memset(packed, 0, sizeof(packed));
    bit_count = expected_size = 0;
    unsigned window = 1u << w;
    unsigned max_length = 1u << l;
    reference(window, 1, w, l); /* history is zero before any literals */
    for (unsigned i = 1; i < window; ++i) literal((uint8_t)(i * 29u));
    /* With W=8,L=4: source [8,24), destination [0,16). The old
     * bulk path incorrectly passed these overlapping spans to memcpy. */
    unsigned length = max_length < 16 ? max_length : 16;
    reference(window - 8, length, w, l);
    reference(window, length, w, l); /* identical physical source/destination */
    reference(1, max_length, w, l); /* self-repeating reference */
    /* Put the next repeated run eight bytes before the ring boundary. */
    while ((expected_size & (window - 1)) != window - 8) literal(0xa7);
    reference(1, max_length, w, l);

    uint32_t rng = 0x12345678u;
    for (unsigned i = 0; i < 2048; ++i) {
        rng = rng * 1664525u + 1013904223u;
        if ((i & 7) == 0) {
            literal((uint8_t)(rng >> 24));
        } else {
            unsigned distance = 1 + ((rng >> 8) % window);
            unsigned limit = max_length < 64 ? max_length : 64;
            reference(distance, 1 + ((rng >> 24) % limit), w, l);
        }
    }
}

static void decode(heatshrink_decoder *dec, size_t input_chunk, size_t output_chunk) {
    heatshrink_decoder_reset(dec);
    uint8_t *output = malloc(output_chunk);
    assert(output);
    size_t consumed = 0, produced = 0;
    size_t packed_size = (bit_count + 7) / 8;
    for (unsigned calls = 0; ; ++calls) {
        assert(calls < 1000000); /* Fail instead of hanging on stalled progress. */
        if (consumed < packed_size) {
            size_t offered = packed_size - consumed;
            if (offered > input_chunk) offered = input_chunk;
            size_t accepted = 0;
            assert(heatshrink_decoder_sink(dec, packed + consumed, offered, &accepted) >= 0);
            consumed += accepted;
        }
        size_t got = 0;
        assert(heatshrink_decoder_poll(dec, output, output_chunk, &got) >= 0);
        assert(got <= output_chunk && produced + got <= expected_size);
        assert(memcmp(output, expected + produced, got) == 0);
        produced += got;
        if (consumed == packed_size &&
            heatshrink_decoder_finish(dec) == HSDR_FINISH_DONE) break;
    }
    assert(produced == expected_size);
    free(output);
}

int main(void) {
#if HEATSHRINK_DYNAMIC_ALLOC
    const unsigned settings[][2] = {{4, 3}, {8, 4}, {8, 7}, {10, 6}, {15, 14}};
    heatshrink_decoder_free(NULL);
#else
    const unsigned settings[][2] = {{HEATSHRINK_STATIC_WINDOW_BITS,
                                    HEATSHRINK_STATIC_LOOKAHEAD_BITS}};
#endif
    for (size_t i = 0; i < sizeof(settings) / sizeof(settings[0]); ++i) {
        unsigned w = settings[i][0], l = settings[i][1];
        make_stream(w, l);
        for (unsigned large_input = 0; large_input < 2; ++large_input) {
#if HEATSHRINK_DYNAMIC_ALLOC
            heatshrink_decoder *dec = heatshrink_decoder_alloc(large_input ? 65535 : 1, w, l);
            assert(dec);
#else
            static heatshrink_decoder state;
            heatshrink_decoder *dec = &state;
            memset(dec, 0xa5, sizeof(*dec));
#endif
            decode(dec, 1, 1);
            decode(dec, 31, 47);
            decode(dec, sizeof(packed), 4096);
#if HEATSHRINK_DYNAMIC_ALLOC
            heatshrink_decoder_free(dec);
#endif
        }
    }
    puts("decoder boundary streams passed");
    return 0;
}
