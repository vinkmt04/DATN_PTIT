idf_component_register(SRCS "audio_hal.c"
                       INCLUDE_DIRS "."
                       REQUIRES esp_driver_i2s esp_driver_gpio freertos esp_ringbuf esp-sr)
