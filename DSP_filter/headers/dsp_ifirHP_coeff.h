#ifndef DSP_IFIRHP_COEFF_H
#define DSP_IFIRHP_COEFF_H

#include <stddef.h>

#define P_HPI_SPEECH_SAMPLE_RATE_HZ 16000
#define P_HPI_SPEECH_L               10
#define P_HPI_SPEECH_NG              129
#define P_HPI_SPEECH_NI              45
#define P_HPI_SPEECH_MG              64
#define P_HPI_SPEECH_MI              22
#define P_HPI_SPEECH_DELAY           662
#define P_HPI_SPEECH_XLEN            4096
#define P_HPI_SPEECH_SLEN            128

#define P_HPI_AUDIO_SAMPLE_RATE_HZ   48000
#define P_HPI_AUDIO_L                20
#define P_HPI_AUDIO_NG               115
#define P_HPI_AUDIO_NI               73
#define P_HPI_AUDIO_MG               57
#define P_HPI_AUDIO_MI               36
#define P_HPI_AUDIO_DELAY            1176
#define P_HPI_AUDIO_XLEN             4096
#define P_HPI_AUDIO_SLEN             256

const float *fir_hpi_g_speech_get_half_coefficients(void);
size_t fir_hpi_g_speech_get_half_coeff_count(void);
const float *fir_hpi_i_speech_get_half_coefficients(void);
size_t fir_hpi_i_speech_get_coeff_count(void);

const float *fir_hpi_g_audio_get_coefficients(void);
size_t fir_hpi_g_audio_get_coeff_count(void);
const float *fir_hpi_i_audio_get_coefficients(void);
size_t fir_hpi_i_audio_get_coeff_count(void);

#endif