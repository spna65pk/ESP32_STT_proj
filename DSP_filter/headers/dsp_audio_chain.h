#ifndef DSP_AUDIO_CHAIN_H
#define DSP_AUDIO_CHAIN_H

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "dsp_decimator.h"
#include "dsp_symmetric_FIR_filter.h"


/**
 * Odczytuje dane z mikrofonu, konwertuje je do float,
 * wykonuje filtracje LPF i decymacje, a nastepnie filtracje HPF.
 *
 * decimator          - zainicjalizowany kontekst decymatora
 * highpass           - zainicjalizowany kontekst symetrycznego filtra HPF
 * raw_buffer         - bufor na surowe dane I2S
 * input_buffer       - bufor na skonwertowane dane float
 * input_capacity     - pojemnosc raw_buffer i input_buffer
 * decimated_buffer   - bufor na probki pomiedzy decymatorem i HPF;
 *                      dostepny do obliczen statystyk tego etapu
 * decimated_capacity - pojemnosc decimated_buffer
 * output_buffer      - bufor na probki po filtracji HPF
 * output_capacity    - pojemnosc output_buffer
 * output_count       - liczba probek wyjsciowych po filtracji HPF
 * timeout_ms         - timeout odczytu I2S
 */
esp_err_t dsp_audio_chain_process(
    dsp_decimator_t *decimator,
    dsp_symmetric_fir_t *highpass,

    int32_t *raw_buffer,
    float *input_buffer,
    size_t input_capacity,

    float *decimated_buffer,
    size_t decimated_capacity,

    float *output_buffer,
    size_t output_capacity,

    size_t *output_count,

    uint32_t timeout_ms
);

#endif