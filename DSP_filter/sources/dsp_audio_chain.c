
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#include "ics_43434.h"
#include "dsp_decimator.h"
#include "dsp_audio_chain.h"

#include <string.h>
#include "esp_cpu.h"

static dsp_chain_timing_t s_timing;

void dsp_audio_chain_timing_reset(void) { memset(&s_timing, 0, sizeof(s_timing)); }
void dsp_audio_chain_timing_get(dsp_chain_timing_t *out) { *out = s_timing; }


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

    uint32_t timeout_ms)
{
    if (decimator == NULL ||
        highpass == NULL ||
        raw_buffer == NULL ||
        s24_buffer == NULL ||
        input_buffer == NULL ||
        decimated_buffer == NULL ||
        output_buffer == NULL ||
        input_capacity == 0 ||
        input_count == NULL ||
        decimated_count == NULL ||
        output_count == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    *input_count = 0;
    *decimated_count = 0;
    *output_count = 0;

    size_t samples_read = 0;

    esp_err_t err = ics43434_read(
        raw_buffer,
        input_capacity,
        &samples_read,
        timeout_ms
    );

    if (err != ESP_OK)
    {
        return err;
    }
    const uint32_t t_post0 = esp_cpu_get_cycle_count();

    *input_count = samples_read;

    // Konwersja PCM 24-bit -> znormalizowany float.
    for (size_t i = 0; i < samples_read; i++)
    {
        const int32_t sample = ics43434_to_s24(raw_buffer[i]);

        s24_buffer[i] = sample;
        input_buffer[i] = (float)sample / 8388608.0f;
    }

    err = dsp_decimator_process(
        decimator,
        input_buffer,
        samples_read,
        decimated_buffer,
        decimated_capacity,
        decimated_count
    );
    if (err != ESP_OK)
    {
        return err;
    }

    
    const uint32_t t_hpf0 = esp_cpu_get_cycle_count();

    err = dsp_symmetric_fir_process(
        highpass,
        decimated_buffer,
        *decimated_count,
        output_buffer,
        output_capacity,
        output_count
    );

    const uint32_t t_hpf1 = esp_cpu_get_cycle_count();

    if (err == ESP_OK)
    {
        const uint32_t hpf_c  = t_hpf1 - t_hpf0;
        const uint32_t post_c = t_hpf1 - t_post0;

        s_timing.post_cycles += post_c;
        s_timing.hpf_cycles  += hpf_c;
        s_timing.hpf_samples += *decimated_count;
        s_timing.blocks++;
        if (post_c > s_timing.post_max_cycles) s_timing.post_max_cycles = post_c;
        if (hpf_c  > s_timing.hpf_max_cycles)  s_timing.hpf_max_cycles  = hpf_c;
    }

    return err;
}
