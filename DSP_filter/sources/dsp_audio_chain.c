
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#include "ics_43434.h"
#include "dsp_decimator.h"
#include "dsp_audio_chain.h"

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
    uint32_t timeout_ms)
{

    size_t samples_read = 0;

    esp_err_t err = ics43434_read(
        raw_buffer,
        input_capacity,
        &samples_read,
        timeout_ms
    );

    if (err != ESP_OK)
    {
        *output_count = 0;
        return err;
    }

    // Konwersja PCM 24-bit -> znormalizowany float.
    for (size_t i = 0; i < samples_read; i++)
    {
        const int32_t sample = ics43434_to_s24(raw_buffer[i]);

        input_buffer[i] = (float)sample / 8388608.0f;
    }

    size_t decimated_count = 0;
    err = dsp_decimator_process(
        decimator,
        input_buffer,
        samples_read,
        decimated_buffer,
        decimated_capacity,
        &decimated_count
    );
    if (err != ESP_OK)
    {
        return err;
    }

    // Statystyki probek posrednich mozna obliczyc przed tym krokiem.
    return dsp_symmetric_fir_process(
        highpass,
        decimated_buffer,
        decimated_count,
        output_buffer,
        output_capacity,
        output_count
    );
}
