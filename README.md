# heatshrink

<p align="center">
  <img src="https://img.shields.io/badge/license-ISC-blue.svg" alt="License" />
  <a href="https://components.espressif.com/components/laride/heatshrink">
    <img src="https://img.shields.io/badge/ESP--IDF-Component-green?logo=Espressif" />
    <img src="https://components.espressif.com/components/laride/heatshrink/badge.svg" alt="Components Registry" />
  </a>
</p>

Heatshrink is a lossless data compression library for embedded systems,
based on LZSS. This repository packages
[heatshrink](https://github.com/atomicobject/heatshrink) as an ESP-IDF
component with speed optimizations for Espressif chips.

## Usage

See the [header files](./include/) and
[test application](./test_apps/heatshrink_test) for API examples.

## Configuration

All options below are available through ESP-IDF Kconfig. Outside ESP-IDF they
can be set with compiler `-D` flags.

### Speed Parameters

These affect encoding or decoding throughput. Encoder and decoder can use
different settings; they do not change the stream format unless noted.

| Option | Default | Description |
| ------ | ------- | ----------- |
| `HEATSHRINK_USE_INDEX` | on | Hash index for the encoder. Adds 2^(W+2) bytes (e.g. 1 KiB at W=8). Output is identical to the linear scan; larger windows see the most speedup. |
| `HEATSHRINK_FAST_BIT_WRITER` | on | Packs up to 8 bits per call. Output and state size unchanged. |
| `HEATSHRINK_FAST_BACKREF_COPY` | on | Bulk copy for non-overlapping decoder back-references. No extra state. |
| `HEATSHRINK_FAST_MATCH` | off | Probes full-length matches with `memcmp`. Helps repetitive data; may hurt noisy input. |
| `HEATSHRINK_MATCH_SEARCH_LIMIT` | 0 | Caps encoder candidates per position. A nonzero value **may change compressed output** but any decoder can still read it. |
| `HEATSHRINK_SIMD_BACKREF_COPY` | off | ESP32-S3 / P4 / S31 PIE copy for ≥32-byte aligned spans. Requires `FAST_BACKREF_COPY`. Adds 15 bytes of alignment padding. **DO NOT call the decoder from an ISR when enabled**.[^simd-isr] |

[^simd-isr]: The PIE copy uses vector registers. Interrupt entry does not save them, so calling the decoder from an ISR overwrites that state and can crash.

### Codec Parameters

> [!NOTE]
> Window and lookahead sizes **must match** between encoder and decoder.
> Mismatched values produce undecodable output.

With dynamic allocation (default), sizes are passed to the `_alloc` API at
runtime. With static allocation (`HEATSHRINK_DYNAMIC_ALLOC=0`), they are
set at compile time:

| Option | Default | Range | Description |
| ------ | ------- | ----- | ----------- |
| `HEATSHRINK_STATIC_WINDOW_BITS` | 8 | 4–15 | Log₂ sliding window. Larger = better compression, more RAM. |
| `HEATSHRINK_STATIC_LOOKAHEAD_BITS` | 4 | 3–14 | Log₂ lookahead. Must be strictly less than window bits. |
| `HEATSHRINK_STATIC_INPUT_BUFFER_SIZE` | 32 | 1–65535 | Decoder input buffer bytes (static mode only). |

### Other Options

| Option | Description |
| ------ | ----------- |
| `HEATSHRINK_MALLOC(SZ)` / `HEATSHRINK_FREE(P, SZ)` | Custom allocator pair (define both; e.g. `heap_caps_malloc`). |
| `HEATSHRINK_DEBUGGING_LOGS` | Enable verbose debug output. |

## Performance

Measured on four boards with ESP-IDF v6.2-dev ([`0dbf385b4a`](https://github.com/espressif/esp-idf/commit/0dbf385b4a1ca51336b1961d9ce440f75cc0cb9f)),
`CONFIG_COMPILER_OPTIMIZATION_PERF=y`, dynamic allocation, encoder index,
fast bit writer and bulk back-reference copy enabled. Values are microseconds
for 100 decodes of 4096 bytes (30-byte input buffer, aligned window/output,
best of three trials). Format: *baseline → optimized*.

| Board | Period 64 (W10/L6) | Period 256 (W12/L8) | Run of 1 (W10/L6) | Random (W10/L6) |
| ----- | -----------------: | -------------------: | -----------------: | ---------------: |
| C5 240 MHz  | 17552 → 13062 | 19807 → 14413 | 12998 → 9582  | 229876 → 156273 |
| S3 240 MHz  | 16012 → 14829 | 19803 → 18482 | 13083 → 12162 | 235000 → 217366 |
| P4 400 MHz  | 7749 → 7356   | 8683 → 8100   | 5706 → 5394  | 95426 → 87196   |
| S31 320 MHz | 10749 → 10210 | 11064 → 10411 | 7103 → 6675  | 119414 → 110383 |

SIMD improves structured-data decoding but can regress on random data; it
remains opt-in. Full measurements including the heap decoder API are in
[`tests/boards/results.csv`](tests/boards/results.csv).

## Testing

**Native build and installation**:

```sh
make -j                     # CLI and static/dynamic libraries
make test                   # native host test suite
make install PREFIX=/tmp/heatshrink-install
make uninstall PREFIX=/tmp/heatshrink-install
make clean
```

**Native host tests** (GCC + AddressSanitizer):

```sh
python3 tests/native/run_all.py            # all categories
python3 tests/native/run_all.py -k cli     # only categories matching "cli"
python3 tests/native/run_all.py -l         # list categories
```

**Board tests** (ESP-IDF):

```sh
bash tests/boards/run.sh esp32c5  /dev/ttyUSB0 /tmp/hs-c5  n
bash tests/boards/run.sh esp32s31 /dev/ttyUSB1 /tmp/hs-s31 y  # SIMD enabled
```

Use a fresh build directory each time. Supported targets: S3, P4, S31, C5.
P4 uses USB Serial/JTAG console; the others use UART.

## Issues

Since this repository contains modifications to the original heatshrink repository, we recommend opening an issue here first.

- https://github.com/laride/heatshrink/issues

## License

ISC, same as the original license.
