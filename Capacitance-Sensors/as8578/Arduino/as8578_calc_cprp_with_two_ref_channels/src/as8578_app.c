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

#include "as8578_app.h"

#include "as8578_config.h"

static const uint8_t k_meas_channels[] = AS8578_MEAS_CHANNELS;

static const as8578_afe_t k_afe = {
    .freq = AS8578_CFG_FREQ,
    .txv = AS8578_CFG_TXV,
    .cbg = AS8578_CFG_CBG,
    .pga = AS8578_CFG_PGA,
    .sdg = AS8578_CFG_SDG,
    .dclk = AS8578_CFG_DCLK,
    .adc_ts = AS8578_CFG_ADC_TS,
    .adc_accu = AS8578_CFG_ADC_ACCU,
    .adc_cs = AS8578_CFG_ADC_CS,
    .var_sen = AS8578_CFG_VAR_SEN,
};

/* Offsets per channel. Both reference channels share the entry of AS8578_REF_LO_CH. */
static uint8_t s_offset_i[AS8578_NUM_CHANNELS];
static uint8_t s_offset_q[AS8578_NUM_CHANNELS];

const as8578_afe_t *as8578_app_afe(void)
{
    return &k_afe;
}

static as8578_err_t measure_refs(as8578_app_result_t *result)
{
    return as8578_measure_pair(AS8578_REF_LO_CH, AS8578_REF_HI_CH, &s_offset_i[AS8578_REF_LO_CH],
                               &s_offset_q[AS8578_REF_LO_CH], &result->ref_lo, &result->ref_hi);
}

static void calc_cp_rp(as8578_app_result_t *result)
{
    /* On error ref_cal is zero, so every channel below reports AS8578_ERR_ARG. */
    (void)as8578_calc_ref_cal(&result->ref_lo, &result->ref_hi, AS8578_REF_LO_PF, AS8578_REF_HI_PF, &result->ref_cal);
    result->sens_c_nominal = as8578_calc_sens_c_nominal(&k_afe);
    for (uint8_t n = 0; n < result->count; n++) {
        as8578_app_channel_t *c = &result->ch[n];
        if (c->err == AS8578_OK) {
            c->err =
                as8578_calc_cp_rp(&c->sample, &result->ref_lo, AS8578_REF_LO_PF, &result->ref_cal, &k_afe, &c->value);
        }
    }
}

as8578_err_t as8578_app_init(uint16_t *status, as8578_app_result_t *result)
{
    if (sizeof(k_meas_channels) > AS8578_NUM_CHANNELS || AS8578_REF_LO_CH >= AS8578_NUM_CHANNELS ||
        AS8578_REF_HI_CH >= AS8578_NUM_CHANNELS) {
        return AS8578_ERR_ARG;
    }
    as8578_err_t err = as8578_init(&k_afe, status);
    if (err != AS8578_OK) {
        return err;
    }

    /* Offset calibration. References: calibrate REF_LO, then adjust the shared pair until both fit the window. */
    err = as8578_offset_calibrate(AS8578_REF_LO_CH, &s_offset_i[AS8578_REF_LO_CH], &s_offset_q[AS8578_REF_LO_CH],
                                  &result->ref_lo);
    if (err != AS8578_OK && err != AS8578_ERR_OFFSET_CAL) {
        return err;
    }
    err = measure_refs(result);
    if (err != AS8578_OK) {
        return err;
    }

    /* A measurement channel that misses the target is reported per channel; offset adjustment continues from there. */
    result->count = (uint8_t)sizeof(k_meas_channels);
    for (uint8_t n = 0; n < result->count; n++) {
        as8578_app_channel_t *c = &result->ch[n];
        c->channel = k_meas_channels[n];
        c->err = as8578_offset_calibrate(c->channel, &s_offset_i[c->channel], &s_offset_q[c->channel], &c->sample);
    }
    return AS8578_OK;
}

as8578_err_t as8578_app_measure(as8578_app_result_t *result)
{
    as8578_err_t err = measure_refs(result);
    if (err != AS8578_OK) {
        return err;
    }

    result->count = (uint8_t)sizeof(k_meas_channels);
    for (uint8_t n = 0; n < result->count; n++) {
        as8578_app_channel_t *c = &result->ch[n];
        c->channel = k_meas_channels[n];
        c->err = as8578_measure(c->channel, &s_offset_i[c->channel], &s_offset_q[c->channel], &c->sample);
    }
    calc_cp_rp(result);
    return AS8578_OK;
}
