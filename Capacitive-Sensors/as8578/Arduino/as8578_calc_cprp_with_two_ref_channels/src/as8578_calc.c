/*****************************************************************************
 *
 * Copyright (C) 2026 Infineon Technologies AG (INFINEON). All rights reserved.
 *
 * THIS SOFTWARE IS PROVIDED "AS IS". NO WARRANTIES, WHETHER EXPRESS, IMPLIED
 * OR STATUTORY, INCLUDING, BUT NOT LIMITED TO, IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE APPLY TO THIS SOFTWARE.
 * INFINEON SHALL NOT, IN ANY CIRCUMSTANCES, BE LIABLE FOR DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES, FOR ANY REASON
 * WHATSOEVER.
 *
 ******************************************************************************/

#include "as8578_calc.h"

#include <math.h>
#include <stddef.h>

#include "as8578_reg.h"

#define PI_F 3.14159265f

/* Nominal sensitivity model. */
#define SENS_BPF_GAIN       5.0f
#define SENS_CURRENT_SCALE  0.05f
#define SENS_ADC_MV_PER_LSB 3.22f

static const float k_freq_khz[4] = {45.45f, 71.43f, 100.0f, 125.0f};
static const float k_txv_vpp[4] = {0.0f, 0.5f, 1.0f, 0.0f};
static const float k_cbg_kohm[4] = {18.0f, 9.0f, 4.5f, 2.25f};
static const float k_pga_gain[8] = {36.0f, 24.0f, 16.0f, 10.67f, 7.11f, 4.74f, 3.16f, 2.11f};

float as8578_calc_freq_khz(uint8_t freq_code)
{
    return k_freq_khz[freq_code & 0x3u];
}

float as8578_calc_sens_c_nominal(const as8578_afe_t *afe)
{
    return 4.0f * SENS_BPF_GAIN * k_cbg_kohm[afe->cbg & 0x3u] * SENS_CURRENT_SCALE * k_pga_gain[afe->pga & 0x7u] *
           (k_txv_vpp[afe->txv & 0x3u] / 2.0f) * (as8578_calc_freq_khz(afe->freq) / 1000.0f) / SENS_ADC_MV_PER_LSB;
}

/* Offset-corrected I/Q of x relative to ref_lo, in normalized ADC counts. */
static void delta_to_ref(const as8578_sample_t *x, const as8578_sample_t *ref_lo, float *di, float *dq)
{
    *di = (float)x->i - (float)ref_lo->i + (float)AS8578_OFFSET_COUNTS * ((int)x->offset_i - (int)ref_lo->offset_i);
    *dq = (float)x->q - (float)ref_lo->q + (float)AS8578_OFFSET_COUNTS * ((int)x->offset_q - (int)ref_lo->offset_q);
}

as8578_err_t as8578_calc_ref_cal(const as8578_sample_t *ref_lo, const as8578_sample_t *ref_hi, float ref_lo_pf,
                                 float ref_hi_pf, as8578_ref_cal_t *cal)
{
    if (cal == NULL) {
        return AS8578_ERR_ARG;
    }
    cal->gamma_rad = 0.0f;
    cal->sens_c = 0.0f;
    if (ref_lo == NULL || ref_hi == NULL || !(ref_lo_pf > 0.0f) || !(ref_hi_pf > ref_lo_pf)) {
        return AS8578_ERR_ARG;
    }

    float ri;
    float rq;
    delta_to_ref(ref_hi, ref_lo, &ri, &rq);
    float r_len = sqrtf(ri * ri + rq * rq);
    if (!(r_len > 0.0f)) {
        return AS8578_ERR_ARG;
    }
    cal->gamma_rad = atan2f(rq, ri);
    cal->sens_c = r_len / (ref_hi_pf - ref_lo_pf);
    return AS8578_OK;
}

as8578_err_t as8578_calc_cp_rp(const as8578_sample_t *meas, const as8578_sample_t *ref_lo, float ref_lo_pf,
                               const as8578_ref_cal_t *cal, const as8578_afe_t *afe, as8578_cp_rp_t *out)
{
    if (meas == NULL || ref_lo == NULL || cal == NULL || afe == NULL || out == NULL || !(cal->sens_c > 0.0f)) {
        return AS8578_ERR_ARG;
    }

    float di;
    float dq;
    delta_to_ref(meas, ref_lo, &di, &dq);
    float cos_g = cosf(cal->gamma_rad);
    float sin_g = sinf(cal->gamma_rad);
    float d_rot_i = di * cos_g + dq * sin_g;
    float d_rot_q = -di * sin_g + dq * cos_g;

    float g_pf = -d_rot_q / cal->sens_c; /* G / omega, in pF */
    out->cp_pf = ref_lo_pf + d_rot_i / cal->sens_c;
    out->g_us = g_pf * 2.0f * PI_F * as8578_calc_freq_khz(afe->freq) / 1000.0f;
    out->rp_valid = out->g_us > 0.0f;
    out->rp_kohm = out->rp_valid ? 1000.0f / out->g_us : 0.0f;
    return AS8578_OK;
}
