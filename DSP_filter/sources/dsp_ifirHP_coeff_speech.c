#include "dsp_ifirHP_coeff.h"

static const float ifir_speech_hpi_g_half[] = {
  7.709664665e-04f,
  7.356420466e-04f,
  4.150252887e-04f,
  -2.746658811e-04f,
  -1.376858070e-03f,
  -2.872934397e-03f,
  -4.665073918e-03f,
  -6.567271214e-03f,
  -8.307501417e-03f,
  -9.542744366e-03f,
  -9.886900150e-03f,
  -8.949734113e-03f,
  -6.383153432e-03f,
  -1.929625593e-03f,
  4.533342438e-03f,
  1.295885263e-02f,
  2.311182475e-02f,
  3.456962656e-02f,
  4.674376901e-02f,
  5.892172204e-02f,
  7.032529360e-02f,
  8.017973768e-02f,
  8.778614833e-02f,
  9.258899907e-02f,
  9.423102527e-02f,
};
static const float ifir_speech_hpi_i_half[] = {
 -1.109756728e-03f,
  -1.482335674e-03f,
  -1.771016472e-03f,
  -1.886501860e-03f,
  -1.726309316e-03f,
  -1.181154556e-03f,
  -1.430434732e-04f,
  1.485474229e-03f,
  3.781608853e-03f,
  6.793026184e-03f,
  1.052981045e-02f,
  1.495852944e-02f,
  1.999911132e-02f,
  2.552504122e-02f,
  3.136712323e-02f,
  3.732075303e-02f,
  4.315633533e-02f,
  4.863218821e-02f,
  5.350903244e-02f,
  5.756499229e-02f,
  6.060995447e-02f,
  6.249815286e-02f,
  6.313796902e-02f,
};

const float *ifir_hpi_g_speech_get_half_coefficients(void)
{
    return ifir_speech_hpi_g_half;
}

size_t ifir_hpi_g_speech_get_coeff_count(void)
{
    return sizeof(ifir_speech_hpi_g_half) / sizeof(ifir_speech_hpi_g_half[0]);
}

const float *ifir_hpi_i_speech_get_half_coefficients(void)
{
    return ifir_speech_hpi_i_half;
}

size_t ifir_hpi_i_speech_get_half_coeff_count(void)
{
    return sizeof(ifir_speech_hpi_i_half) / sizeof(ifir_speech_hpi_i_half[0]);
}
