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

/**
 * @file as8578_calc.h
 * @brief Calculations on AS8578 samples. Pure C, no hardware access.
 *
 * Offset-corrected I/Q of a channel X relative to the low reference channel LO:
 * @code
 * dI = I_X - I_LO + 80 * (offI_X - offI_LO)      dQ likewise
 * @endcode
 */
#ifndef AS8578_CALC_H
#define AS8578_CALC_H

#include <stdbool.h>
#include <stdint.h>

#include "as8578_driver.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Parallel RC model of a sensor channel. */
typedef struct {
    float cp_pf;   /**< Parallel capacitance in pF. */
    float g_us;    /**< Parallel conductance in uS. */
    float rp_kohm; /**< Parallel resistance 1 / g_us in kOhm, only valid when @c rp_valid. */
    bool rp_valid; /**< False when g_us <= 0, i.e. no measurable resistive part. */
} as8578_cp_rp_t;

/** @brief Capacitance axis of the I/Q plane, measured with the two reference channels. */
typedef struct {
    float gamma_rad; /**< Angle of the capacitance axis, atan2(rQ, rI), in rad. */
    float sens_c;    /**< Sensitivity s = |r| / (ref_hi_pf - ref_lo_pf) in LSB/pF. */
} as8578_ref_cal_t;

/**
 * @brief Sensor drive frequency of a FREQ code.
 *
 * @param[in] freq_code FREQ register code 0..3.
 * @return Frequency in kHz: 45.45, 71.43, 100 or 125.
 */
float as8578_calc_freq_khz(uint8_t freq_code);

/**
 * @brief Nominal capacitance sensitivity from the AFE settings.
 *
 * S_C = 4 * 5 * CBG[kOhm] * 0.05 * PGA * (TXV[Vpp] / 2) * f[MHz] / 3.22 mV.
 *
 * @param[in] afe AFE register codes (FREQ, TXV, CBG and PGA are used).
 * @return Sensitivity in LSB/pF of the normalized I/Q values.
 */
float as8578_calc_sens_c_nominal(const as8578_afe_t *afe);

/**
 * @brief Capacitance axis from the two reference channels.
 *
 * r = REF_HI - REF_LO is a pure capacitance step:
 * @code
 * gamma = atan2(rQ, rI)
 * s     = |r| / (ref_hi_pf - ref_lo_pf)
 * @endcode
 *
 * @param[in]  ref_lo    Sample of the low reference channel.
 * @param[in]  ref_hi    Sample of the high reference channel.
 * @param[in]  ref_lo_pf Capacitance of the low reference in pF, see AS8578_REF_LO_PF.
 * @param[in]  ref_hi_pf Capacitance of the high reference in pF, must be greater than @p ref_lo_pf.
 * @param[out] cal       Receives gamma and s; set to zero on error.
 * @return AS8578_OK, or AS8578_ERR_ARG for NULL pointers, invalid reference values or identical
 *         reference samples.
 */
as8578_err_t as8578_calc_ref_cal(const as8578_sample_t *ref_lo, const as8578_sample_t *ref_hi, float ref_lo_pf,
                                 float ref_hi_pf, as8578_ref_cal_t *cal);

/**
 * @brief Cp and Rp of a channel, using the capacitance axis from as8578_calc_ref_cal().
 *
 * d = meas - REF_LO is rotated by -gamma, so the capacitance axis becomes +I' and the
 * conductance axis -Q' (90 degrees clockwise), then scaled by s:
 * @code
 * d'I =  dI * cos(gamma) + dQ * sin(gamma)
 * d'Q = -dI * sin(gamma) + dQ * cos(gamma)
 * Cp  = ref_lo_pf + d'I / s
 * G   = 2*pi*f * (-d'Q) / s
 * Rp  = 1 / G
 * @endcode
 * Reference and measured samples must use the same AFE settings.
 *
 * @param[in]  meas      Sample of the measured channel.
 * @param[in]  ref_lo    Sample of the low reference channel.
 * @param[in]  ref_lo_pf Capacitance of the low reference in pF.
 * @param[in]  cal       Capacitance axis from as8578_calc_ref_cal().
 * @param[in]  afe       AFE register codes (FREQ is used).
 * @param[out] out       Receives Cp, G and Rp.
 * @return AS8578_OK, or AS8578_ERR_ARG for NULL pointers or a calibration with s <= 0.
 */
as8578_err_t as8578_calc_cp_rp(const as8578_sample_t *meas, const as8578_sample_t *ref_lo, float ref_lo_pf,
                               const as8578_ref_cal_t *cal, const as8578_afe_t *afe, as8578_cp_rp_t *out);

#ifdef __cplusplus
}
#endif

#endif /* AS8578_CALC_H */
