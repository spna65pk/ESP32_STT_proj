#ifndef FIR_COEFFICIENTS_H
#define FIR_COEFFICIENTS_H

#include <stddef.h>

/* FIR filter lengths */
#define P_DECIM_SPEECH_LEN  261
#define P_DECIM_SPEECH_HALF 131   /* h[0..M], M = (LEN-1)/2 */

#define P_HP_SPEECH_LEN  511
#define P_HP_SPEECH_HALF 256   /* h[0..M], M = (LEN-1)/2 */


#define P_HP_AUDIO_LEN  1073
#define P_HP_AUDIO_HALF 537   /* h[0..M], M = (LEN-1)/2 */

#define P_LP_AUDIO_LEN  23
#define P_LP_AUDIO_HALF 12   /* h[0..M], M = (LEN-1)/2 */




/* Getters for full audio filters */
const float *fir_lpf_audio_get_coefficients(void);
size_t fir_lpf_audio_get_coeff_count(void);

const float *fir_hpf_audio_get_coefficients(void);
size_t fir_hpf_audio_get_coeff_count(void);


/* Getters for speech filters */
const float *fir_lpf_speech_get_coefficients(void);
size_t fir_lpf_speech_get_coeff_count(void);

const float *fir_hpf_speech_get_coefficients(void);
size_t fir_hpf_speech_get_coeff_count(void);

#endif /* FIR_COEFFICIENTS_H */