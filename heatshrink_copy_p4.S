/* Copy aligned 16-byte spans into the output and decoder window.
 * Window spans may overlap only when destination <= source (forward-safe);
 * output must be disjoint from the window. Shared by ESP32-P4 and ESP32-S31.
 * Arguments: a0=window destination, a1=output, a2=window source,
 * a3=byte count (positive multiple of 16). ESP32-P4/ESP32-S31 PIE only. */
    .text
    .balign 4
    .option norvc
    .global heatshrink_copy16_simd
    .type heatshrink_copy16_simd, @function
heatshrink_copy16_simd:
    srli a3, a3, 4
    esp.lp.setup 0, a3, 1f
        esp.vld.128.ip q0, a2, 16
        esp.vst.128.ip q0, a1, 16
1:      esp.vst.128.ip q0, a0, 16
    ret
    .size heatshrink_copy16_simd, .-heatshrink_copy16_simd
