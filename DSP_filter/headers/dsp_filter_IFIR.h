#ifndef DSP_IFIR_HPF_H
#define DSP_IFIR_HPF_H

#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

typedef struct
{
    const float *g_half;   // filtr ksztaltujacy: g[0..Mg], srodek na koncu
    size_t g_taps;         // pelna dlugosc Ng (nieparzysta)
    size_t stretch;        // L

    const float *i_half;   // filtr usuwajacy obrazy: i[0..Mi], srodek na koncu
    size_t i_taps;         // pelna dlugosc Ni (nieparzysta)

    float *x_state;        // historia wejscia, 2 * x_len floatow
    size_t x_len;
    size_t x_write;

    float *y_state;        // historia wyjscia G, 2 * Ni floatow
    size_t y_write;

    size_t delay;          // D, opoznienie calego filtra w probkach
    bool initialized;
} dsp_ifir_hpf_t;

/* Dlugosc historii wejscia (w probkach); bufor x_state ma miec 2x tyle. */
size_t dsp_ifir_hpf_x_len(size_t g_taps, size_t stretch, size_t i_taps);

#define DSP_IFIR_HPF_X_STATE_LEN(G, L, I) \
    (2u * ((((G) - 1u) * (L) + 1u) > ((((G) - 1u) * (L)) / 2u + ((I) - 1u) / 2u + 1u) \
           ? (((G) - 1u) * (L) + 1u) \
           : ((((G) - 1u) * (L)) / 2u + ((I) - 1u) / 2u + 1u)))

#define DSP_IFIR_HPF_Y_STATE_LEN(I) (2u * (I))

esp_err_t dsp_ifir_hpf_init(
    dsp_ifir_hpf_t *f,
    const float *g_half, size_t g_taps, size_t stretch,
    const float *i_half, size_t i_taps,
    float *x_state, size_t x_state_len,
    float *y_state, size_t y_state_len);

esp_err_t dsp_ifir_hpf_process(
    dsp_ifir_hpf_t *f,
    const float *input, size_t input_count,
    float *output, size_t output_capacity,
    size_t *output_count);

esp_err_t dsp_ifir_hpf_reset(dsp_ifir_hpf_t *f);
esp_err_t dsp_ifir_hpf_deinit(dsp_ifir_hpf_t *f);

#endif