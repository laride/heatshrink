set(heatshrink_sources "heatshrink_encoder.c" "heatshrink_decoder.c")
if(CONFIG_HEATSHRINK_SIMD_BACKREF_COPY)
    if(CONFIG_IDF_TARGET_ESP32S3)
        list(APPEND heatshrink_sources "heatshrink_copy_s3.S")
    elseif(CONFIG_IDF_TARGET_ESP32P4 OR CONFIG_IDF_TARGET_ESP32S31)
        list(APPEND heatshrink_sources "heatshrink_copy_p4.S")
    endif()
endif()

idf_component_register(SRCS ${heatshrink_sources}
                        INCLUDE_DIRS "include")
