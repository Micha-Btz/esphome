
set(app_sources "epd_driver.c"
                "render.c"
                "display_ops.c"
                "tps65185.c"
                "pca9555.c"
                "font.c"
                "lut.c"
                "board_specific.c"
				"builtin_waveforms.c"
                "i2s_data_bus.c"
                "rmt_pulse.c"
				"highlevel.c"
				"epd_temperature.c")


if(IDF_VERSION_MAJOR GREATER_EQUAL 5)
    set(ADC_REQUIRES esp_adc)
else()
    set(ADC_REQUIRES esp_adc_cal)
endif()

idf_component_register(SRCS ${app_sources} INCLUDE_DIRS "include" REQUIRES ${ADC_REQUIRES})

set_source_files_properties("lut.c" PROPERTIES COMPILE_OPTIONS -mno-fix-esp32-psram-cache-issue)
