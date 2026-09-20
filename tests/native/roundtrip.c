#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "heatshrink_decoder.h"
#include "heatshrink_encoder.h"

#ifndef HEATSHRINK_TEST_LEN
#define HEATSHRINK_TEST_LEN 8192
#endif

static uint8_t input[HEATSHRINK_TEST_LEN];
static uint8_t compressed[2 * sizeof(input) + 64];
static uint8_t decoded[sizeof(input) + 64];
static uint64_t encoded_digest = UINT64_C(1469598103934665603);

static void fill_input(unsigned kind, size_t len) {
    uint32_t rng = 0x12345678;
    for (size_t i = 0; i < len; ++i) {
        rng = rng * 1664525u + 1013904223u;
        switch (kind) {
        case 0: input[i] = (uint8_t)(i & 15); break;
        case 1: input[i] = (uint8_t)((i / 64) & 3); break;
        case 2: input[i] = (uint8_t)(rng >> 24); break;
        default: input[i] = (uint8_t)((i / 257) ? (i & 31) : (rng >> 24)); break;
        }
    }
}

static void roundtrip(uint8_t window_bits, uint8_t lookahead_bits,
                      size_t len, size_t input_chunk, size_t output_chunk) {
#if HEATSHRINK_DYNAMIC_ALLOC
    heatshrink_encoder *enc = heatshrink_encoder_alloc(window_bits, lookahead_bits);
    heatshrink_decoder *dec = heatshrink_decoder_alloc(31, window_bits, lookahead_bits);
#else
    static heatshrink_encoder enc_state;
    static heatshrink_decoder dec_state;
    heatshrink_encoder *enc = &enc_state;
    heatshrink_decoder *dec = &dec_state;
    (void)window_bits;
    (void)lookahead_bits;
    heatshrink_encoder_reset(enc);
    heatshrink_decoder_reset(dec);
#endif
    assert(enc && dec);

    size_t consumed = 0, packed = 0;
    while (consumed < len) {
        size_t took = 0;
        size_t offered = len - consumed;
        if (offered > input_chunk) offered = input_chunk;
        assert(heatshrink_encoder_sink(enc, input + consumed, offered, &took) >= 0);
        consumed += took;
        do {
            size_t got = 0;
            size_t room = sizeof(compressed) - packed;
            if (room > output_chunk) room = output_chunk;
            HSE_poll_res res = heatshrink_encoder_poll(enc, compressed + packed,
                room, &got);
            assert(res >= 0);
            packed += got;
            if (res == HSER_POLL_EMPTY) break;
        } while (1);
    }
    /* EMPTY must mean finished: callers may stop polling on it. */
    HSE_poll_res last_poll = HSER_POLL_MORE;
    while (heatshrink_encoder_finish(enc) == HSER_FINISH_MORE) {
        assert(last_poll != HSER_POLL_EMPTY);
        size_t got = 0;
        size_t room = sizeof(compressed) - packed;
        if (room > output_chunk) room = output_chunk;
        last_poll = heatshrink_encoder_poll(enc, compressed + packed,
            room, &got);
        assert(last_poll >= 0);
        packed += got;
    }
    for (size_t i = 0; i < packed; ++i) {
        encoded_digest = (encoded_digest ^ compressed[i]) * UINT64_C(1099511628211);
    }

    size_t sunk = 0, unpacked = 0;
    while (sunk < packed) {
        size_t took = 0;
        size_t offered = packed - sunk;
        if (offered > input_chunk) offered = input_chunk;
        assert(heatshrink_decoder_sink(dec, compressed + sunk, offered, &took) >= 0);
        sunk += took;
        do {
            size_t got = 0;
            size_t room = sizeof(decoded) - unpacked;
            if (room > output_chunk) room = output_chunk;
            assert(room > 0);
            HSD_poll_res res = heatshrink_decoder_poll(dec, decoded + unpacked,
                room, &got);
            assert(res >= 0);
            unpacked += got;
            if (res == HSDR_POLL_EMPTY) break;
        } while (1);
    }
    while (heatshrink_decoder_finish(dec) == HSDR_FINISH_MORE) {
        size_t got = 0;
        size_t room = sizeof(decoded) - unpacked;
        if (room > output_chunk) room = output_chunk;
        assert(room > 0);
        assert(heatshrink_decoder_poll(dec, decoded + unpacked, room, &got) >= 0);
        unpacked += got;
    }
    if (unpacked != len || memcmp(input, decoded, len)) {
        fprintf(stderr, "mismatch w=%u l=%u len=%zu in=%zu out=%zu got=%zu\n",
            window_bits, lookahead_bits, len, input_chunk, output_chunk, unpacked);
        abort();
    }
#if HEATSHRINK_DYNAMIC_ALLOC
    heatshrink_encoder_free(enc);
    heatshrink_decoder_free(dec);
#endif
}

int main(void) {
#if HEATSHRINK_DYNAMIC_ALLOC
    heatshrink_encoder_free(NULL);
#if defined(HEATSHRINK_TEST_W15)
    const uint8_t settings[][2] = {{15, 4}};
#else
    const uint8_t settings[][2] = {
        {4, 3}, {8, 4}, {8, 7}, {10, 5}, {12, 8}, {15, 14}
    };
#endif
#else
    const uint8_t settings[][2] = {{HEATSHRINK_STATIC_WINDOW_BITS,
                                    HEATSHRINK_STATIC_LOOKAHEAD_BITS}};
#endif
    for (size_t s = 0; s < sizeof(settings) / sizeof(settings[0]); ++s) {
        for (size_t len = 0; len <= 17; ++len) {
            fill_input(2, len);
            roundtrip(settings[s][0], settings[s][1], len, 1, 1);
        }
        for (unsigned kind = 0; kind < 4; ++kind) {
            fill_input(kind, sizeof(input));
            roundtrip(settings[s][0], settings[s][1], sizeof(input), 1, 1);
            roundtrip(settings[s][0], settings[s][1], sizeof(input), 31, 47);
            roundtrip(settings[s][0], settings[s][1], sizeof(input), 4096, 4096);
        }
    }
    printf("heatshrink roundtrips passed: %016llx\n",
           (unsigned long long)encoded_digest);
    return 0;
}
