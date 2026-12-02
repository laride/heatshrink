/* Same contract as heatshrink_copy_p4.S, using the Xtensa windowed ABI.
 * Arguments: a2=window destination, a3=output, a4=window source,
 * a5=byte count (positive multiple of 16). ESP32-S3 PIE only. */
    .text
    .balign 4
    .global heatshrink_copy16_simd
    .type heatshrink_copy16_simd, @function
heatshrink_copy16_simd:
    entry sp, 32
    srli a5, a5, 4
    loopgtz a5, 1f
        ee.vld.128.ip q0, a4, 16
        ee.vst.128.ip q0, a3, 16
        ee.vst.128.ip q0, a2, 16
1:
    retw
    .size heatshrink_copy16_simd, .-heatshrink_copy16_simd
