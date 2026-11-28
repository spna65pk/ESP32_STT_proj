#ifndef DSP_AUDIO_CHAIN_H
#define DSP_AUDIO_CHAIN_H

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "dsp_decimator.h"


/**
 * Odczytuje dane z mikrofonu, konwertuje je do float,
 * a następnie wykonuje filtrację LPF i decymację.
 *
 * decimator       - zainicjalizowany kontekst decymatora
 * raw_buffer      - bufor na surowe dane I2S
 * input_buffer    - bufor na skonwertowane dane float
 * input_capacity - pojemność buforów wejściowych
 * output_buffer   - bufor na dane po decymacji
 * output_capacity - pojemność bufora wyjściowego
 * output_count    - liczba wygenerowanych próbek
 * timeout_ms     - timeout odczytu I2S
 */
esp_err_t dsp_audio_chain_process(
    dsp_decimator_t *decimator,

    int32_t *raw_buffer,
    float *input_buffer,
    size_t input_capacity,

    float *output_buffer,
    size_t output_capacity,

    size_t *output_count,

    uint32_t timeout_ms
);

#endif