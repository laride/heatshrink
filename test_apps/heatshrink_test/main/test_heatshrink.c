/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: ISC
 */


#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include "unity.h"
#include "heatshrink_encoder.h"
#include "heatshrink_decoder.h"
#include "heatshrink_config.h"
#include "esp_timer.h"

void app_main(void)
{
    printf(" /$$                             /$$              /$$                 /$$           /$$\n");
    printf("| $$                            | $$             | $$                |__/          | $$\n");
    printf("| $$$$$$$   /$$$$$$   /$$$$$$  /$$$$$$   /$$$$$$$| $$$$$$$   /$$$$$$  /$$ /$$$$$$$ | $$   /$$\n");
    printf("| $$__  $$ /$$__  $$ |____  $$|_  $$_/  /$$_____/| $$__  $$ /$$__  $$| $$| $$__  $$| $$  /$$/\n");
    printf("| $$  \\ $$| $$$$$$$$  /$$$$$$$  | $$   |  $$$$$$ | $$  \\ $$| $$  \\__/| $$| $$  \\ $$| $$$$$$/\n");
    printf("| $$  | $$| $$_____/ /$$__  $$  | $$ /$$\\____  $$| $$  | $$| $$      | $$| $$  | $$| $$_  $$ \n");
    printf("| $$  | $$|  $$$$$$$|  $$$$$$$  |  $$$$//$$$$$$$/| $$  | $$| $$      | $$| $$  | $$| $$ \\  $$\n");
    printf("|__/  |__/ \\_______/ \\_______/   \\___/ |_______/ |__/  |__/|__/      |__/|__/  |__/|__/  \\__\n");

    unity_run_menu();
}

// Test configuration
#if HEATSHRINK_DYNAMIC_ALLOC
    #define ENCODER_WINDOW_SZ2 8
    #define ENCODER_LOOKAHEAD_SZ2 4
    #define DECODER_INPUT_BUFFER_SIZE 256
    #define DECODER_WINDOW_SZ2 8
    #define DECODER_LOOKAHEAD_SZ2 4
#else
    // Use static configuration from heatshrink_config.h
#endif

// Helper to fill buffer with pseudo-random data
static void fill_random(uint8_t *buf, size_t size, unsigned int seed) {
    srand(seed);
    for (size_t i = 0; i < size; i++) {
        buf[i] = (uint8_t)(rand() & 0xFF);
    }
}

// Helper to Compress and Decompress data
static void test_compress_decompress(uint8_t *input, size_t input_len) {
    // --- ENCODING ---
    size_t sunk_total = 0;
    size_t polled_total = 0;
    size_t comp_sz = input_len * 2 + 64; // Plenty of space
    uint8_t *comp = malloc(comp_sz);
    TEST_ASSERT_NOT_NULL(comp);
    
#if HEATSHRINK_DYNAMIC_ALLOC
    heatshrink_encoder *hse = heatshrink_encoder_alloc(ENCODER_WINDOW_SZ2, ENCODER_LOOKAHEAD_SZ2);
#else
    static heatshrink_encoder hse_static;
    heatshrink_encoder *hse = &hse_static;
    heatshrink_encoder_reset(hse);
#endif
    TEST_ASSERT_NOT_NULL(hse);

    // Sink input with polling
    while (sunk_total < input_len) {
        size_t count = 0;
        HSE_sink_res sres = heatshrink_encoder_sink(hse, &input[sunk_total], input_len - sunk_total, &count);
        TEST_ASSERT_TRUE(sres >= 0);
        sunk_total += count;

        HSE_poll_res pres;
        do {
            size_t out_sz = 0;
            pres = heatshrink_encoder_poll(hse, &comp[polled_total], comp_sz - polled_total, &out_sz);
            TEST_ASSERT_TRUE(pres >= 0);
            polled_total += out_sz;
        } while (pres == HSER_POLL_MORE);
    }

    // Finish
    HSE_finish_res fres = heatshrink_encoder_finish(hse);
    while (fres == HSER_FINISH_MORE) {
        size_t out_sz = 0;
        HSE_poll_res pres = heatshrink_encoder_poll(hse, &comp[polled_total], comp_sz - polled_total, &out_sz);
        TEST_ASSERT_TRUE(pres >= 0);
        polled_total += out_sz;
        fres = heatshrink_encoder_finish(hse);
    }
    TEST_ASSERT_EQUAL(HSER_FINISH_DONE, fres);

#if HEATSHRINK_DYNAMIC_ALLOC
    heatshrink_encoder_free(hse);
#endif

    // --- DECODING ---
    size_t decomp_sz = input_len + 64;
    uint8_t *decomp = malloc(decomp_sz);
    TEST_ASSERT_NOT_NULL(decomp);

#if HEATSHRINK_DYNAMIC_ALLOC
    heatshrink_decoder *hsd = heatshrink_decoder_alloc(DECODER_INPUT_BUFFER_SIZE, DECODER_WINDOW_SZ2, DECODER_LOOKAHEAD_SZ2);
#else
    static heatshrink_decoder hsd_static;
    heatshrink_decoder *hsd = &hsd_static;
    heatshrink_decoder_reset(hsd);
#endif
    TEST_ASSERT_NOT_NULL(hsd);

    size_t decoded_sunk_total = 0;
    size_t decoded_polled_total = 0;
    
    // Sink compressed data with polling
    while (decoded_sunk_total < polled_total) {
        size_t sink_sz = 0;
        HSD_sink_res d_sres = heatshrink_decoder_sink(hsd, &comp[decoded_sunk_total], polled_total - decoded_sunk_total, &sink_sz);
        TEST_ASSERT_TRUE(d_sres >= 0);
        decoded_sunk_total += sink_sz;

        HSD_poll_res d_pres;
        do {
            size_t out_sz = 0;
            d_pres = heatshrink_decoder_poll(hsd, &decomp[decoded_polled_total], decomp_sz - decoded_polled_total, &out_sz);
            TEST_ASSERT_TRUE(d_pres >= 0);
            decoded_polled_total += out_sz;
        } while (d_pres == HSDR_POLL_MORE);
    }
    
    HSD_finish_res d_fres = heatshrink_decoder_finish(hsd);
     while (d_fres == HSDR_FINISH_MORE) {
         size_t out_sz = 0;
         HSD_poll_res d_pres = heatshrink_decoder_poll(hsd, &decomp[decoded_polled_total], decomp_sz - decoded_polled_total, &out_sz);
         TEST_ASSERT_TRUE(d_pres >= 0);
         decoded_polled_total += out_sz;
         d_fres = heatshrink_decoder_finish(hsd);
     }
    TEST_ASSERT_EQUAL(HSDR_FINISH_DONE, d_fres);

    // Verify
    TEST_ASSERT_EQUAL(input_len, decoded_polled_total);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(input, decomp, input_len);

#if HEATSHRINK_DYNAMIC_ALLOC
    heatshrink_decoder_free(hsd);
#endif
    free(comp);
    free(decomp);
}

TEST_CASE("Heatshrink Basic Round Trip", "[heatshrink]")
{
    char *input = "The quick brown fox jumps over the lazy dog";
    test_compress_decompress((uint8_t*)input, strlen(input) + 1); // include null terminator
}

TEST_CASE("Heatshrink Pattern Repetition", "[heatshrink]")
{
    size_t len = 512;
    uint8_t *input = malloc(len);
    TEST_ASSERT_NOT_NULL(input);
    for (size_t i = 0; i < len; i++) {
        input[i] = (uint8_t)(i % 16); // Repeating pattern
    }
    test_compress_decompress(input, len);
    free(input);
}

TEST_CASE("Heatshrink Random Data", "[heatshrink]")
{
    size_t len = 1024; // 1KB Random
    uint8_t *input = malloc(len);
    TEST_ASSERT_NOT_NULL(input);
    fill_random(input, len, 12345);
    test_compress_decompress(input, len);
    free(input);
}

TEST_CASE("Heatshrink Small Input", "[heatshrink]")
{
    uint8_t input[] = {0x01, 0x02, 0x03, 0x04, 0x05};
    test_compress_decompress(input, sizeof(input));
}

TEST_CASE("Heatshrink Exact Buffer Size", "[heatshrink]")
{
    // Test boundary conditions where buffer sizes match exactly
     char *input = "12345678"; // 8 bytes (9 with null)
     test_compress_decompress((uint8_t*)input, 9);
}

#if HEATSHRINK_DYNAMIC_ALLOC
/* Exercise long, non-overlapping references and the one-byte poll boundary.
 * Aligned buffers also make the optional PIE path reachable on S3/P4. */
static uint8_t bench_input[4096] __attribute__((aligned(16)));
static uint8_t bench_packed[2 * sizeof(bench_input) + 64] __attribute__((aligned(16)));
static uint8_t bench_output[sizeof(bench_input) + 64] __attribute__((aligned(16)));
static uint8_t decoder_storage[sizeof(heatshrink_decoder) + 30 + 4096
    + HEATSHRINK_DECODER_WINDOW_ALIGNMENT_SLACK]
    __attribute__((aligned(16)));

static void decode_benchmark_sample(heatshrink_decoder *dec, size_t packed_size,
                                    size_t output_chunk) {
    heatshrink_decoder_reset(dec);
    size_t sunk = 0, produced = 0;
    while (sunk < packed_size) {
        size_t accepted = 0;
        HSD_sink_res sr = heatshrink_decoder_sink(dec, bench_packed + sunk,
            packed_size - sunk, &accepted);
        TEST_ASSERT_TRUE(sr >= 0);
        sunk += accepted;
        HSD_poll_res pr;
        do {
            size_t got = 0;
            size_t room = sizeof(bench_output) - produced;
            if (room > output_chunk) room = output_chunk;
            TEST_ASSERT_TRUE(room > 0);
            pr = heatshrink_decoder_poll(dec, bench_output + produced, room, &got);
            TEST_ASSERT_TRUE(pr >= 0);
            produced += got;
        } while (pr == HSDR_POLL_MORE);
    }
    while (heatshrink_decoder_finish(dec) == HSDR_FINISH_MORE) {
        size_t got = 0;
        size_t room = sizeof(bench_output) - produced;
        if (room > output_chunk) room = output_chunk;
        TEST_ASSERT_TRUE(room > 0);
        TEST_ASSERT_TRUE(heatshrink_decoder_poll(dec, bench_output + produced,
            room, &got) >= 0);
        produced += got;
    }
    TEST_ASSERT_EQUAL(sizeof(bench_input), produced);
}

static int64_t time_decode(heatshrink_decoder *dec, size_t packed) {
    decode_benchmark_sample(dec, packed, 1);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(bench_input, bench_output, sizeof(bench_input));
    int64_t best = INT64_MAX;
    for (unsigned trial = 0; trial < 3; ++trial) {
        int64_t start = esp_timer_get_time();
        for (unsigned i = 0; i < 100; ++i) {
            decode_benchmark_sample(dec, packed, sizeof(bench_output));
        }
        int64_t elapsed = esp_timer_get_time() - start;
        TEST_ASSERT_EQUAL_UINT8_ARRAY(bench_input, bench_output, sizeof(bench_input));
        if (elapsed < best) best = elapsed;
    }
    return best;
}

TEST_CASE("Long reference streaming and decode timing", "[heatshrink]")
{
    const struct { uint8_t window_bits, lookahead_bits; size_t period; } samples[] = {
        {10, 6, 64}, {12, 8, 256}, {10, 6, 1}, {10, 6, 0}
    };
    for (size_t sample = 0; sample < sizeof(samples) / sizeof(samples[0]); ++sample) {
        uint32_t rng = 0x12345678u;
        for (size_t i = 0; i < sizeof(bench_input); ++i) {
            rng = rng * 1664525u + 1013904223u;
            bench_input[i] = samples[sample].period ?
                (uint8_t)(i % samples[sample].period) : (uint8_t)(rng >> 24);
        }
        heatshrink_encoder *enc = heatshrink_encoder_alloc(samples[sample].window_bits,
                                                           samples[sample].lookahead_bits);
        TEST_ASSERT_NOT_NULL(enc);
        int64_t encode_start = esp_timer_get_time();
        size_t sunk = 0, packed = 0;
        while (sunk < sizeof(bench_input)) {
            size_t accepted = 0;
            TEST_ASSERT_TRUE(heatshrink_encoder_sink(enc, bench_input + sunk,
                sizeof(bench_input) - sunk, &accepted) >= 0);
            sunk += accepted;
            HSE_poll_res pr;
            do {
                size_t got = 0;
                pr = heatshrink_encoder_poll(enc, bench_packed + packed,
                    sizeof(bench_packed) - packed, &got);
                TEST_ASSERT_TRUE(pr >= 0);
                packed += got;
            } while (pr == HSER_POLL_MORE);
        }
        while (heatshrink_encoder_finish(enc) == HSER_FINISH_MORE) {
            size_t got = 0;
            TEST_ASSERT_TRUE(heatshrink_encoder_poll(enc, bench_packed + packed,
                sizeof(bench_packed) - packed, &got) >= 0);
            packed += got;
        }
        int64_t encode_time = esp_timer_get_time() - encode_start;
        heatshrink_encoder_free(enc);

        heatshrink_decoder *dec = (heatshrink_decoder *)decoder_storage;
        /* Small input chunks stress suspend/resume while the aligned output
         * makes the optional PIE back-reference copy reachable. */
        dec->input_buffer_size = 30;
        dec->window_sz2 = samples[sample].window_bits;
        dec->lookahead_sz2 = samples[sample].lookahead_bits;
        heatshrink_decoder_reset(dec);
        TEST_ASSERT_EQUAL(0, ((uintptr_t)HEATSHRINK_DECODER_WINDOW_BUFFER(dec)) & 15);
        int64_t elapsed = time_decode(dec, packed);
        printf("heatshrink w=%u l=%u period=%zu 4096 bytes: encode %lld us, decode 100x %lld us, "
               "packed %zu bytes, bulk=%d simd=%d\n",
               samples[sample].window_bits, samples[sample].lookahead_bits,
               samples[sample].period,
               (long long)encode_time,
               (long long)elapsed, packed,
               HEATSHRINK_FAST_BACKREF_COPY, HEATSHRINK_SIMD_BACKREF_COPY);

        /* Cover the public dynamic-allocation API with a typical 256-byte
         * input buffer, including the PIE window alignment when enabled. */
        heatshrink_decoder *heap_dec = heatshrink_decoder_alloc(256,
            samples[sample].window_bits, samples[sample].lookahead_bits);
        TEST_ASSERT_NOT_NULL(heap_dec);
#if HEATSHRINK_SIMD_BACKREF_COPY
        TEST_ASSERT_EQUAL(0, ((uintptr_t)HEATSHRINK_DECODER_WINDOW_BUFFER(heap_dec)) & 15);
#endif
        elapsed = time_decode(heap_dec, packed);
        printf("heatshrink heap decode w=%u l=%u 100x: %lld us, window align=%zu\n",
               samples[sample].window_bits, samples[sample].lookahead_bits,
               (long long)elapsed,
               (size_t)((uintptr_t)HEATSHRINK_DECODER_WINDOW_BUFFER(heap_dec) & 15));
        heatshrink_decoder_free(heap_dec);
    }

    const char *text_sample = "The quick brown fox jumps over the lazy dog. ";
    size_t text_sample_len = strlen(text_sample);
    uint32_t rng = 0x12345678u;
    for (unsigned kind = 0; kind < 2; ++kind) {
        for (size_t i = 0; i < sizeof(bench_input); ++i) {
            rng = rng * 1664525u + 1013904223u;
            bench_input[i] = kind == 0 ? (uint8_t)(rng >> 24) :
                (uint8_t)text_sample[i % text_sample_len];
        }
        heatshrink_encoder *enc = heatshrink_encoder_alloc(10, 6);
        TEST_ASSERT_NOT_NULL(enc);
        size_t sunk = 0, packed = 0;
        int64_t start = esp_timer_get_time();
        while (sunk < sizeof(bench_input)) {
            size_t accepted = 0;
            TEST_ASSERT_TRUE(heatshrink_encoder_sink(enc, bench_input + sunk,
                sizeof(bench_input) - sunk, &accepted) >= 0);
            sunk += accepted;
            HSE_poll_res pr;
            do {
                size_t got = 0;
                pr = heatshrink_encoder_poll(enc, bench_packed + packed,
                    sizeof(bench_packed) - packed, &got);
                TEST_ASSERT_TRUE(pr >= 0);
                packed += got;
            } while (pr == HSER_POLL_MORE);
        }
        while (heatshrink_encoder_finish(enc) == HSER_FINISH_MORE) {
            size_t got = 0;
            TEST_ASSERT_TRUE(heatshrink_encoder_poll(enc, bench_packed + packed,
                sizeof(bench_packed) - packed, &got) >= 0);
            packed += got;
        }
        printf("heatshrink encode w=10 l=6 %s 4096 bytes: %lld us, packed %zu\n",
               kind == 0 ? "random" : "text",
               (long long)(esp_timer_get_time() - start), packed);
        heatshrink_encoder_free(enc);
    }
}
#endif

#if HEATSHRINK_SIMD_BACKREF_COPY
TEST_CASE("SIMD copy spans and guards", "[heatshrink]")
{
    extern void heatshrink_copy16_simd(uint8_t *, uint8_t *, const uint8_t *, size_t);
    static uint8_t window[160] __attribute__((aligned(16)));
    static uint8_t output[160] __attribute__((aligned(16)));
    uint8_t original[160];
    const unsigned sources[] = {16, 32, 80};
    for (unsigned s = 0; s < sizeof(sources) / sizeof(sources[0]); ++s) {
        for (size_t count = 16; count <= 64; count += 16) {
            for (unsigned i = 0; i < sizeof(window); ++i) window[i] = (uint8_t)i;
            memcpy(original, window, sizeof(window));
            memset(output, 0xa5, sizeof(output));
            /* Identical, forward-safe overlapping, and disjoint ring spans. */
            heatshrink_copy16_simd(window + 16, output + 16, window + sources[s], count);
            TEST_ASSERT_EQUAL_UINT8_ARRAY(original + sources[s], output + 16, count);
            TEST_ASSERT_EQUAL_UINT8_ARRAY(original + sources[s], window + 16, count);
            TEST_ASSERT_EQUAL_UINT8_ARRAY(original, window, 16);
            TEST_ASSERT_EQUAL_UINT8_ARRAY(original + 16 + count, window + 16 + count,
                                         sizeof(window) - 16 - count);
            TEST_ASSERT_EQUAL_HEX8(0xa5, output[15]);
            TEST_ASSERT_EQUAL_HEX8(0xa5, output[16 + count]);
        }
    }
}
#endif
