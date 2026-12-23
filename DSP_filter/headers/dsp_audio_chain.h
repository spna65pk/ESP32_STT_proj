#ifndef DSP_AUDIO_CHAIN_H
#define DSP_AUDIO_CHAIN_H

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "dsp_decimator.h"
#include "dsp_symmetric_FIR_filter.h"


typedef struct {
    uint64_t call_cycles;
    uint64_t post_cycles;
    uint64_t hpf_cycles;
    uint64_t hpf_samples;
    uint32_t blocks;
    uint32_t post_max_cycles;
    uint32_t hpf_max_cycles;
} dsp_chain_timing_t;

void dsp_audio_chain_timing_reset(void);
void dsp_audio_chain_timing_get(dsp_chain_timing_t *out);

/**
 * Odczytuje dane z mikrofonu, konwertuje je do signed PCM24 i float,
 * wykonuje filtracje LPF i decymacje, a nastepnie filtracje HPF.
 *
 * decimator          - zainicjalizowany kontekst decymatora
 * highpass           - zainicjalizowany kontekst symetrycznego filtra HPF
 * raw_buffer         - bufor na surowe dane I2S
 * s24_buffer         - bufor na skonwertowane probki PCM24
 * input_buffer       - bufor na skonwertowane dane float
 * input_capacity     - pojemnosc raw_buffer, s24_buffer i input_buffer
 * decimated_buffer   - bufor na probki pomiedzy decymatorem i HPF;
 *                      dostepny do obliczen statystyk tego etapu
 * decimated_capacity - pojemnosc decimated_buffer
 * output_buffer      - bufor na probki po filtracji HPF
 * output_capacity    - pojemnosc output_buffer
 * input_count        - liczba probek odczytanych z mikrofonu
 * decimated_count    - liczba probek wygenerowanych przez decymator
 * output_count       - liczba probek wyjsciowych po filtracji HPF
 * timeout_ms         - timeout odczytu I2S
 */
esp_err_t dsp_audio_chain_process(
    dsp_decimator_t *decimator,
    dsp_symmetric_fir_t *highpass,

    int32_t *raw_buffer,
    int32_t *s24_buffer,
    float *input_buffer,
    size_t input_capacity,

    float *decimated_buffer,
    size_t decimated_capacity,

    float *output_buffer,
    size_t output_capacity,

    size_t *input_count,
    size_t *decimated_count,
    size_t *output_count,

    uint32_t timeout_ms
);

#endif