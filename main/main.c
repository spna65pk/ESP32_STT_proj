#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "driver/usb_serial_jtag.h"
#include "dsp_audio_chain.h"
#include "dsp_filter_IFIR.h"
#include "dsp_ifirHP_coeff.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "config_file_ICS43434.h"
#include "ics_43434.h"
#include "dsp_coeff_speech_n_audio.h"

#include "esp_cpu.h"
#include "sdkconfig.h"

#define CAPTURE_SECONDS 10U
#define DECIMATION_FACTOR 3U
#define READ_SAMPLES 480U
#define FRAME_HEADER_SIZE 15U
#define USB_WRITE_TIMEOUT_MS 5000U

static const char *TAG = "AUDIO_CAPTURE";
static const uint8_t FRAME_MAGIC[4] = {'A', 'C', 'A', 'P'};

enum
{
    FRAME_READY = 0,
    FRAME_METADATA = 1,
    FRAME_RAW = 2,
    FRAME_S24 = 3,
    FRAME_ZERO_STUFFED = 4,
    FRAME_DONE = 5,
    FRAME_ERROR = 6,
    FRAME_HPF = 7,
    FRAME_STATS = 8,
    FRAME_TIMING = 9,
};

static dsp_decimator_t s_decimator;
static dsp_ifir_hpf_t s_highpass;

static int32_t s_raw_buffer[READ_SAMPLES];
static int32_t s_s24_buffer[READ_SAMPLES];
static float s_input_buffer[READ_SAMPLES];
static float s_decimated_buffer[READ_SAMPLES];
static float s_output_buffer[READ_SAMPLES];
static float s_decimator_state[2 * P_DECIM_SPEECH_LEN];
static float s_ifir_x_state[DSP_IFIR_HPF_X_STATE_LEN(
    P_HPI_SPEECH_NG,
    P_HPI_SPEECH_L,
    P_HPI_SPEECH_NI
)];
static float s_ifir_y_state[DSP_IFIR_HPF_Y_STATE_LEN(P_HPI_SPEECH_NI)];

static esp_err_t usb_write_all(const void *data, size_t size)
{
    const uint8_t *bytes = data;
    size_t sent = 0;

    while (sent < size)
    {
        const int written = usb_serial_jtag_write_bytes(
            bytes + sent,
            size - sent,
            pdMS_TO_TICKS(USB_WRITE_TIMEOUT_MS)
        );

        if (written <= 0)
        {
            return ESP_FAIL;
        }

        sent += (size_t)written;
    }

    return ESP_OK;
}

static esp_err_t send_frame(
    uint8_t type,
    uint64_t first_index,
    const void *payload,
    uint16_t payload_size)
{
    uint8_t header[FRAME_HEADER_SIZE];

    memcpy(header, FRAME_MAGIC, sizeof(FRAME_MAGIC));
    header[4] = type;
    header[5] = (uint8_t)(payload_size & 0xFFU);
    header[6] = (uint8_t)(payload_size >> 8);

    for (size_t i = 0; i < sizeof(first_index); i++)
    {
        header[7 + i] = (uint8_t)(first_index >> (8U * i));
    }

    esp_err_t err = usb_write_all(header, sizeof(header));
    if (err != ESP_OK || payload_size == 0)
    {
        return err;
    }

    return usb_write_all(payload, payload_size);
}

static void put_u32_le(uint8_t *buffer, uint32_t value)
{
    buffer[0] = (uint8_t)value;
    buffer[1] = (uint8_t)(value >> 8);
    buffer[2] = (uint8_t)(value >> 16);
    buffer[3] = (uint8_t)(value >> 24);
}

static void put_u64_le(uint8_t *buffer, uint64_t value)
{
    put_u32_le(buffer, (uint32_t)value);
    put_u32_le(buffer + 4, (uint32_t)(value >> 32));
}

static esp_err_t wait_for_capture_start(void)
{
    ESP_LOGI(TAG, "Waiting for capture host command on USB Serial/JTAG");

    for (;;)
    {
        uint8_t command = 0;
        const int bytes_read = usb_serial_jtag_read_bytes(
            &command,
            sizeof(command),
            pdMS_TO_TICKS(250)
        );

        if (bytes_read > 0 && command == 'S')
        {
            esp_log_level_set("*", ESP_LOG_NONE);
            return send_frame(FRAME_READY, 0, NULL, 0);
        }
    }
}

static esp_err_t initialize_audio_pipeline(ics43434_config_t *config)
{
    *config = ics43434_get_default_config(ICS43434_MODE_HIGH_PERFORMANCE);

    esp_err_t err = ics43434_init(config);
    if (err != ESP_OK)
    {
        return err;
    }

    err = dsp_decimator_init(
        &s_decimator,
        fir_lpf_speech_get_coefficients(),
        s_decimator_state,
        fir_lpf_speech_get_coeff_count(),
        DECIMATION_FACTOR
    );
    if (err != ESP_OK)
    {
        (void)ics43434_deinit();
        return err;
    }

    err = dsp_ifir_hpf_init(
        &s_highpass,
        ifir_hpi_g_speech_get_half_coefficients(),
        P_HPI_SPEECH_NG,
        P_HPI_SPEECH_L,
        ifir_hpi_i_speech_get_half_coefficients(),
        P_HPI_SPEECH_NI,
        s_ifir_x_state,
        sizeof(s_ifir_x_state) / sizeof(s_ifir_x_state[0]),
        s_ifir_y_state,
        sizeof(s_ifir_y_state) / sizeof(s_ifir_y_state[0])
    );
    if (err != ESP_OK)
    {
        (void)dsp_decimator_deinit(&s_decimator);
        (void)ics43434_deinit();
    }

    return err;
}

static esp_err_t deinitialize_audio_pipeline(esp_err_t result)
{
    esp_err_t err = dsp_ifir_hpf_deinit(&s_highpass);
    if (result == ESP_OK && err != ESP_OK)
    {
        result = err;
    }

    err = dsp_decimator_deinit(&s_decimator);
    if (result == ESP_OK && err != ESP_OK)
    {
        result = err;
    }

    err = ics43434_deinit();
    if (result == ESP_OK && err != ESP_OK)
    {
        result = err;
    }

    return result;
}

static esp_err_t run_capture(void)
{
    ics43434_config_t config;
    esp_err_t err = initialize_audio_pipeline(&config);
    if (err != ESP_OK)
    {
        return err;
    }

    const uint64_t total_samples =
        (uint64_t)config.sample_rate * CAPTURE_SECONDS;
    uint8_t metadata[12];
    put_u32_le(metadata, config.sample_rate);
    put_u32_le(metadata + 4, DECIMATION_FACTOR);
    put_u32_le(metadata + 8, (uint32_t)total_samples);
    uint64_t samples_captured = 0;

    uint64_t call_cycles_sum = 0;
    uint32_t call_cycles_max = 0;
    dsp_audio_chain_timing_reset();

    err = send_frame(FRAME_METADATA, 0, metadata, sizeof(metadata));
    if (err != ESP_OK)
    {
        goto cleanup;
    }

    while (samples_captured < total_samples)
    {
        const uint64_t samples_remaining = total_samples - samples_captured;
        const size_t input_capacity =
            (samples_remaining < READ_SAMPLES)
                ? (size_t)samples_remaining
                : READ_SAMPLES;

        size_t input_count = 0;
        size_t decimated_count = 0;
        size_t output_count = 0;
        const uint32_t t_call0 = esp_cpu_get_cycle_count();

        err = dsp_audio_chain_process(
            &s_decimator,
            &s_highpass,
            s_raw_buffer,
            s_s24_buffer,
            s_input_buffer,
            input_capacity,
            s_decimated_buffer,
            READ_SAMPLES,
            s_output_buffer,
            READ_SAMPLES,
            &input_count,
            &decimated_count,
            &output_count,
            ICS43434_DEFAULT_READ_TIMEOUT_MS
        );
        if (err != ESP_OK)
        {
            goto cleanup;
        }

        if (input_count == 0 || output_count != decimated_count)
        {
            err = ESP_ERR_INVALID_STATE;
            goto cleanup;
        }

        const uint32_t call_c = esp_cpu_get_cycle_count() - t_call0;
        call_cycles_sum += call_c;
        if (call_c > call_cycles_max) call_cycles_max = call_c;

        const uint64_t first_decimated_index =
            samples_captured +
            ((DECIMATION_FACTOR - (samples_captured % DECIMATION_FACTOR)) %
             DECIMATION_FACTOR);

        const uint16_t input_payload_size =
            (uint16_t)(input_count * sizeof(int32_t));
        const uint16_t decimated_payload_size =
            (uint16_t)(decimated_count * sizeof(float));

        err = send_frame(
            FRAME_RAW,
            samples_captured,
            s_raw_buffer,
            input_payload_size
        );
        if (err == ESP_OK)
        {
            err = send_frame(
                FRAME_S24,
                samples_captured,
                s_s24_buffer,
                input_payload_size
            );
        }
        if (err == ESP_OK)
        {
            // The PC receiver inserts zeros at the other 48 kHz indices.
            err = send_frame(
                FRAME_ZERO_STUFFED,
                first_decimated_index,
                s_decimated_buffer,
                decimated_payload_size
            );
        }
        if (err == ESP_OK)
        {
            err = send_frame(
                FRAME_HPF,
                first_decimated_index,
                s_output_buffer,
                (uint16_t)(output_count * sizeof(float))
            );
        }
        if (err != ESP_OK)
        {
            goto cleanup;
        }

        samples_captured += input_count;
    }

cleanup:    
    {
        uint8_t stats[4];
        put_u32_le(stats, ics43434_get_overflow_count());
        if (err == ESP_OK)
        {
            err = send_frame(FRAME_STATS, 0, stats, sizeof(stats));
        }
    }
        {
        dsp_chain_timing_t tm;
        dsp_audio_chain_timing_get(&tm);

        uint8_t t[52];
        put_u32_le(t +  0, (uint32_t)CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ * 1000000U);
        put_u32_le(t +  4, tm.blocks);
        put_u32_le(t +  8, call_cycles_max);
        put_u32_le(t + 12, tm.post_max_cycles);
        put_u32_le(t + 16, tm.hpf_max_cycles);
        put_u64_le(t + 20, call_cycles_sum);
        put_u64_le(t + 28, tm.post_cycles);
        put_u64_le(t + 36, tm.hpf_cycles);
        put_u64_le(t + 44, tm.hpf_samples);

        if (err == ESP_OK)
        {
            err = send_frame(FRAME_TIMING, 0, t, sizeof(t));
        }
    }

    err = deinitialize_audio_pipeline(err);
    if (err != ESP_OK)
    {
        return err;
    }

    return send_frame(FRAME_DONE, samples_captured, NULL, 0);
}


static void drain_rx(void)
{
    uint8_t buf[64];
    while (usb_serial_jtag_read_bytes(buf, sizeof(buf), 0) > 0) {}
}

void app_main(void)
{
    if (!usb_serial_jtag_is_driver_installed())
    {
        usb_serial_jtag_driver_config_t usb_config =
            USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
        usb_config.tx_buffer_size = 16 * 1024;
        usb_config.rx_buffer_size = 512;
        ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&usb_config));
    }

    for (;;)
    {
        esp_err_t err = wait_for_capture_start();
        if (err == ESP_OK)
        {
            err = run_capture();
        }

        if (err != ESP_OK)
        {
            uint8_t error_payload[4];
            put_u32_le(error_payload, (uint32_t)err);
            (void)send_frame(FRAME_ERROR, 0, error_payload, sizeof(error_payload));
        }

        (void)usb_serial_jtag_wait_tx_done(pdMS_TO_TICKS(10000));
        vTaskDelay(pdMS_TO_TICKS(1000));  // pozwól skryptowi zamknąć port
        drain_rx();                        // wyrzuć nadmiarowe 'S'
    }
}
