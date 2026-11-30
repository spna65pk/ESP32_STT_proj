#ifndef DSP_SYMMETRIC_FIR_FILTER_H
#define DSP_SYMMETRIC_FIR_FILTER_H

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

/**
 * Kontekst pojedynczej instancji symetrycznego filtra FIR.
 *
 * coeffs_half:
 *     Wspolczynniki od zewnetrznego tapu do srodka, h[0..M].
 *     Wymagana dlugosc: (num_taps + 1) / 2.
 *
 * state:
 *     Podwojny bufor historii probek o rozmiarze 2 * num_taps.
 */
typedef struct
{
    const float *coeffs_half;
    float *state;

    size_t num_taps;
    size_t write_index;

    bool initialized;

} dsp_symmetric_fir_t;

/**
 * Inicjalizuje symetryczny FIR.
 *
 * num_taps musi byc nieparzyste i wynosic co najmniej 3.
 * Wspolczynniki half sa podane od zewnetrznego tapu do srodka.
 */
esp_err_t dsp_symmetric_fir_init(
    dsp_symmetric_fir_t *filter,
    const float *coeffs_half,
    float *state_buffer,
    size_t num_taps
);

/**
 * Przetwarza blok probek uzywajac folded FIR.
 *
 * input/output moga wskazywac ten sam bufor. output_capacity
 * musi wynosic co najmniej input_count. Stan jest zachowywany
 * pomiedzy wywolaniami.
 */
esp_err_t dsp_symmetric_fir_process(
    dsp_symmetric_fir_t *filter,
    const float *input,
    size_t input_count,
    float *output,
    size_t output_capacity,
    size_t *output_count
);

/**
 * Zeruje historie probek bez zmiany wspolczynnikow.
 */
esp_err_t dsp_symmetric_fir_reset(dsp_symmetric_fir_t *filter);

/**
 * Czysci strukture. Nie zwalnia pamieci.
 */
esp_err_t dsp_symmetric_fir_deinit(dsp_symmetric_fir_t *filter);

#endif /* DSP_SYMMETRIC_FIR_FILTER_H */
