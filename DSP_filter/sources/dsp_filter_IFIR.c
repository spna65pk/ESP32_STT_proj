#include <stdint.h>
#include <string.h>

#include "dsp_filter_IFIR.h"

size_t dsp_ifir_hpf_x_len(size_t g_taps, size_t stretch, size_t i_taps)
{
    const size_t span  = (g_taps - 1) * stretch + 1;                       // rozpietosc G(z^L)
    const size_t delay = ((g_taps - 1) * stretch) / 2 + (i_taps - 1) / 2;  // D
    return (span > delay + 1) ? span : delay + 1;
}

esp_err_t dsp_ifir_hpf_init(
    dsp_ifir_hpf_t *f,
    const float *g_half, size_t g_taps, size_t stretch,
    const float *i_half, size_t i_taps,
    float *x_state, size_t x_state_len,
    float *y_state, size_t y_state_len)
{
    if (f == NULL || g_half == NULL || i_half == NULL ||
        x_state == NULL || y_state == NULL ||
        g_taps < 3 || (g_taps % 2) == 0 ||
        i_taps < 3 || (i_taps % 2) == 0 ||
        stretch < 1 ||
        g_taps > 4096 || i_taps > 4096 || stretch > 256)   // ochrona przed przepelnieniem
    {
        return ESP_ERR_INVALID_ARG;
    }

    const size_t x_len = dsp_ifir_hpf_x_len(g_taps, stretch, i_taps);

    if (x_state_len < 2 * x_len || y_state_len < 2 * i_taps)
    {
        return ESP_ERR_INVALID_SIZE;
    }

    memset(x_state, 0, 2 * x_len * sizeof(float));
    memset(y_state, 0, 2 * i_taps * sizeof(float));
    memset(f, 0, sizeof(*f));

    f->g_half  = g_half;
    f->g_taps  = g_taps;
    f->stretch = stretch;
    f->i_half  = i_half;
    f->i_taps  = i_taps;
    f->x_state = x_state;
    f->x_len   = x_len;
    f->y_state = y_state;
    f->delay   = ((g_taps - 1) * stretch) / 2 + (i_taps - 1) / 2;
    f->initialized = true;

    return ESP_OK;
}

esp_err_t dsp_ifir_hpf_process(
    dsp_ifir_hpf_t *f,
    const float *input, size_t input_count,
    float *output, size_t output_capacity,
    size_t *output_count)
{
    if (f == NULL || !f->initialized || output_count == NULL ||
        (input_count > 0 && input == NULL))
    {
        return ESP_ERR_INVALID_ARG;
    }

    *output_count = 0;

    if (input_count > output_capacity ||
        (input_count > 0 && output == NULL))
    {
        return ESP_ERR_INVALID_SIZE;
    }

    const size_t Ng = f->g_taps;
    const size_t Mg = (Ng - 1) / 2;
    const size_t L  = f->stretch;
    const size_t Ni = f->i_taps;
    const size_t Mi = (Ni - 1) / 2;
    const size_t Lx = f->x_len;
    const size_t D  = f->delay;

    const float *g = f->g_half;
    const float *h = f->i_half;
    float *xs = f->x_state;
    float *ys = f->y_state;

    size_t wx = f->x_write;
    size_t wy = f->y_write;

    for (size_t n = 0; n < input_count; n++)
    {
        const float x = input[n];

        xs[wx] = x;
        xs[wx + Lx] = x;
        const float *cx = &xs[wx + Lx];

        /* Stopien 1: rozciagniety, symetryczny FIR G(z^L). */
        float a1 = 0.0f;
        for (size_t k = 0; k < Mg; k++)
        {
            a1 += g[k] * (cx[-(ptrdiff_t)(k * L)] +
                          cx[-(ptrdiff_t)((Ng - 1 - k) * L)]);
        }
        a1 += g[Mg] * cx[-(ptrdiff_t)(Mg * L)];

        /* Stopien 2: krotki, symetryczny FIR I(z). */
        ys[wy] = a1;
        ys[wy + Ni] = a1;
        const float *cy = &ys[wy + Ni];

        float lp = 0.0f;
        for (size_t k = 0; k < Mi; k++)
        {
            lp += h[k] * (cy[-(ptrdiff_t)k] +
                          cy[-(ptrdiff_t)(Ni - 1 - k)]);
        }
        lp += h[Mi] * cy[-(ptrdiff_t)Mi];

        /* HPF = x[n-D] - LPF. */
        output[n] = cx[-(ptrdiff_t)D] - lp;

        if (++wx == Lx) wx = 0;
        if (++wy == Ni) wy = 0;
    }

    f->x_write = wx;
    f->y_write = wy;
    *output_count = input_count;

    return ESP_OK;
}

esp_err_t dsp_ifir_hpf_reset(dsp_ifir_hpf_t *f)
{
    if (f == NULL || !f->initialized)
    {
        return ESP_ERR_INVALID_ARG;
    }

    memset(f->x_state, 0, 2 * f->x_len * sizeof(float));
    memset(f->y_state, 0, 2 * f->i_taps * sizeof(float));
    f->x_write = 0;
    f->y_write = 0;

    return ESP_OK;
}

esp_err_t dsp_ifir_hpf_deinit(dsp_ifir_hpf_t *f)
{
    if (f == NULL || !f->initialized)
    {
        return ESP_ERR_INVALID_ARG;
    }

    memset(f, 0, sizeof(*f));
    return ESP_OK;
}