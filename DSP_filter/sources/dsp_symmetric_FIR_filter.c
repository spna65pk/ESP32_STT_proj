
#include <stdint.h>
#include <string.h>

#include "dsp_symmetric_FIR_filter.h"

esp_err_t dsp_symmetric_fir_init(
    dsp_symmetric_fir_t *filter,
    const float *coeffs_half,
    float *state_buffer,
    size_t num_taps)
{
    if (filter == NULL ||
        coeffs_half == NULL ||
        state_buffer == NULL ||
        num_taps < 3 ||
        (num_taps % 2) == 0 ||
        num_taps > SIZE_MAX / (2u * sizeof(float)))
    {
        return ESP_ERR_INVALID_ARG;
    }

    memset(state_buffer, 0, 2 * num_taps * sizeof(float));
    memset(filter, 0, sizeof(*filter));

    filter->coeffs_half = coeffs_half;
    filter->state = state_buffer;
    filter->num_taps = num_taps;
    filter->write_index = 0;
    filter->initialized = true;

    return ESP_OK;
}


esp_err_t dsp_symmetric_fir_process(
    dsp_symmetric_fir_t *filter,
    const float *input,
    size_t input_count,
    float *output,
    size_t output_capacity,
    size_t *output_count)
{
    if (filter == NULL ||
        !filter->initialized ||
        filter->coeffs_half == NULL ||
        filter->state == NULL ||
        output_count == NULL ||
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

    const size_t N = filter->num_taps;
    const size_t M = (N - 1) / 2;
    const float *coeffs = filter->coeffs_half;
    float *state = filter->state;
    size_t write = filter->write_index;

    for (size_t i = 0; i < input_count; i++)
    {
        state[write] = input[i];
        state[write + N] = input[i];

        const float *current = &state[write + N];
        float acc = 0.0f;

        for (size_t k = 0; k < M; k++)
        {
            acc += coeffs[k] *
                   (current[-(ptrdiff_t)k] +
                    current[-(ptrdiff_t)(N - 1 - k)]);
        }

        acc += coeffs[M] * current[-(ptrdiff_t)M];
        output[i] = acc;

        write++;
        if (write == N)
        {
            write = 0;
        }
    }

    filter->write_index = write;
    *output_count = input_count;

    return ESP_OK;
}


esp_err_t dsp_symmetric_fir_reset(dsp_symmetric_fir_t *filter)
{
    if (filter == NULL ||
        !filter->initialized ||
        filter->state == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    memset(filter->state, 0, 2 * filter->num_taps * sizeof(float));
    filter->write_index = 0;

    return ESP_OK;
}


esp_err_t dsp_symmetric_fir_deinit(dsp_symmetric_fir_t *filter)
{
    if (filter == NULL || !filter->initialized)
    {
        return ESP_ERR_INVALID_ARG;
    }

    memset(filter, 0, sizeof(*filter));

    return ESP_OK;
}
