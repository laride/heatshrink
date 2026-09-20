/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: ISC
 */

#ifndef HEATSHRINK_CONFIG_H
#define HEATSHRINK_CONFIG_H

#if __has_include("sdkconfig.h")
    #include "sdkconfig.h"
    #define HEATSHRINK_HAS_SDKCONFIG 1
    #if defined(CONFIG_HEATSHRINK_DYNAMIC_ALLOC) && CONFIG_HEATSHRINK_DYNAMIC_ALLOC
        #define HEATSHRINK_DYNAMIC_ALLOC 1
    #else
        #define HEATSHRINK_DYNAMIC_ALLOC 0
    #endif
#else
    #define HEATSHRINK_HAS_SDKCONFIG 0
    #ifndef HEATSHRINK_DYNAMIC_ALLOC
        #define HEATSHRINK_DYNAMIC_ALLOC 1
    #endif
#endif

#if HEATSHRINK_DYNAMIC_ALLOC
    /* Optional replacement of malloc/free. Both must be defined together;
     * SZ is the size passed to HEATSHRINK_MALLOC for the same pointer. */
    #if defined(HEATSHRINK_MALLOC) != defined(HEATSHRINK_FREE)
        #error "Define both HEATSHRINK_MALLOC and HEATSHRINK_FREE, or neither"
    #endif
    #ifndef HEATSHRINK_MALLOC
        #define HEATSHRINK_MALLOC(SZ) malloc(SZ)
        #define HEATSHRINK_FREE(P, SZ) free(P)
    #endif
#else
    /* Required parameters for static configuration */
    #if defined(CONFIG_HEATSHRINK_STATIC_INPUT_BUFFER_SIZE)
        #define HEATSHRINK_STATIC_INPUT_BUFFER_SIZE CONFIG_HEATSHRINK_STATIC_INPUT_BUFFER_SIZE
    #elif !defined(HEATSHRINK_STATIC_INPUT_BUFFER_SIZE)
        #define HEATSHRINK_STATIC_INPUT_BUFFER_SIZE 32
    #endif

    #if defined(CONFIG_HEATSHRINK_STATIC_WINDOW_BITS)
        #define HEATSHRINK_STATIC_WINDOW_BITS CONFIG_HEATSHRINK_STATIC_WINDOW_BITS
    #elif !defined(HEATSHRINK_STATIC_WINDOW_BITS)
        #define HEATSHRINK_STATIC_WINDOW_BITS 8
    #endif

    #if defined(CONFIG_HEATSHRINK_STATIC_LOOKAHEAD_BITS)
        #define HEATSHRINK_STATIC_LOOKAHEAD_BITS CONFIG_HEATSHRINK_STATIC_LOOKAHEAD_BITS
    #elif !defined(HEATSHRINK_STATIC_LOOKAHEAD_BITS)
        #define HEATSHRINK_STATIC_LOOKAHEAD_BITS 4
    #endif

    #if HEATSHRINK_STATIC_INPUT_BUFFER_SIZE < 1 || HEATSHRINK_STATIC_INPUT_BUFFER_SIZE > 65535
        #error "Heatshrink static input buffer size must be 1..65535"
    #endif
    #if HEATSHRINK_STATIC_WINDOW_BITS < 4 || HEATSHRINK_STATIC_WINDOW_BITS > 15
        #error "Heatshrink static window bits must be 4..15"
    #endif
    #if HEATSHRINK_STATIC_LOOKAHEAD_BITS < 3 || \
        HEATSHRINK_STATIC_LOOKAHEAD_BITS >= HEATSHRINK_STATIC_WINDOW_BITS
        #error "Heatshrink static lookahead bits must be at least 3 and less than window bits"
    #endif
#endif

/* Turn on logging for debugging. */
#ifndef HEATSHRINK_DEBUGGING_LOGS
    #if defined(CONFIG_HEATSHRINK_DEBUGGING_LOGS)
        #define HEATSHRINK_DEBUGGING_LOGS CONFIG_HEATSHRINK_DEBUGGING_LOGS
    #else
        #define HEATSHRINK_DEBUGGING_LOGS 0
    #endif
#endif

/* Use indexing for faster compression. (This requires additional space.) */
#ifndef HEATSHRINK_USE_INDEX
    #if HEATSHRINK_HAS_SDKCONFIG
        #if defined(CONFIG_HEATSHRINK_USE_INDEX) && CONFIG_HEATSHRINK_USE_INDEX
            #define HEATSHRINK_USE_INDEX 1
        #else
            #define HEATSHRINK_USE_INDEX 0
        #endif
    #else
        #define HEATSHRINK_USE_INDEX 1
    #endif
#endif

#ifndef HEATSHRINK_FAST_MATCH
    #if defined(CONFIG_HEATSHRINK_FAST_MATCH)
        #define HEATSHRINK_FAST_MATCH CONFIG_HEATSHRINK_FAST_MATCH
    #else
        #define HEATSHRINK_FAST_MATCH 0
    #endif
#endif

#ifndef HEATSHRINK_FAST_BIT_WRITER
    #if defined(CONFIG_HEATSHRINK_FAST_BIT_WRITER)
        #define HEATSHRINK_FAST_BIT_WRITER CONFIG_HEATSHRINK_FAST_BIT_WRITER
    #else
        #define HEATSHRINK_FAST_BIT_WRITER 0
    #endif
#endif

#ifndef HEATSHRINK_MATCH_SEARCH_LIMIT
    #if defined(CONFIG_HEATSHRINK_MATCH_SEARCH_LIMIT)
        #define HEATSHRINK_MATCH_SEARCH_LIMIT CONFIG_HEATSHRINK_MATCH_SEARCH_LIMIT
    #else
        #define HEATSHRINK_MATCH_SEARCH_LIMIT 0
    #endif
#endif

/* Decoder copy strategies do not change the stream format or state size. */
#ifndef HEATSHRINK_FAST_BACKREF_COPY
    #if defined(CONFIG_HEATSHRINK_FAST_BACKREF_COPY)
        #define HEATSHRINK_FAST_BACKREF_COPY CONFIG_HEATSHRINK_FAST_BACKREF_COPY
    #else
        #define HEATSHRINK_FAST_BACKREF_COPY 0
    #endif
#endif

#ifndef HEATSHRINK_SIMD_BACKREF_COPY
    #if defined(CONFIG_HEATSHRINK_SIMD_BACKREF_COPY)
        #define HEATSHRINK_SIMD_BACKREF_COPY CONFIG_HEATSHRINK_SIMD_BACKREF_COPY
    #else
        #define HEATSHRINK_SIMD_BACKREF_COPY 0
    #endif
#endif

#endif
