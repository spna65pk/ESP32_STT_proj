idf_component_register(
    SRCS
        "main.c"
        "../code_ICS43434/sources/ics43434.c"
        "../DSP_filter/sources/dsp_filter.c"
        "../DSP_filter/sources/dsp_decimator.c"
        "../DSP_filter/sources/dsp_audio_chain.c"
        "../DSP_filter/sources/dsp_filter_IFIR.c"
        "../DSP_filter/sources/dsp_symmetric_FIR_filter.c"
        "../DSP_filter/sources/dsp_coeff_audio.c"
        "../DSP_filter/sources/dsp_coeff_speech.c"
        "../DSP_filter/sources/dsp_ifirHP_coeff_speech.c"
        "../DSP_filter/sources/dsp_ifirHP_coeff_audio.c"
        "../Audio_stats/sources/audio_stats_serial.c"
        "../FFT/sources/fft.c"

    INCLUDE_DIRS
        "."
        "../code_ICS43434/headers"
        "../DSP_filter/headers"
        "../Audio_stats/headers/"
        "../FFT/headers"
        

    REQUIRES
        esp_driver_i2s
        esp_driver_gpio
        esp_driver_usb_serial_jtag
)