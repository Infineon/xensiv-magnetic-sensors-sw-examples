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
 * @file as8578_app.h
 * @brief Measurement application built on the driver and the calculations.
 *
 * Start-up runs the chip start-up and offset calibration of all channels. Each measurement then
 * measures both reference channels (sharing one offset pair) and every channel of
 * AS8578_MEAS_CHANNELS with offset adjustment, and calculates Cp/Rp. All settings come from
 * as8578_config.h.
 */
#ifndef AS8578_APP_H
#define AS8578_APP_H

#include <stdint.h>

#include "as8578_calc.h"
#include "as8578_driver.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Result of one measurement channel. */
typedef struct {
    uint8_t channel;        /**< Channel 0..9. */
    as8578_err_t err;       /**< Result of this channel; @c value is only valid when AS8578_OK. */
    as8578_sample_t sample; /**< Last conversion of this channel. */
    as8578_cp_rp_t value;   /**< Cp/Rp from the dual-reference calculation. */
} as8578_app_channel_t;

/** @brief Result of start-up calibration or of one measurement. */
typedef struct {
    as8578_sample_t ref_lo;   /**< Low reference channel AS8578_REF_LO_CH. */
    as8578_sample_t ref_hi;   /**< High reference channel AS8578_REF_HI_CH. */
    as8578_ref_cal_t ref_cal; /**< Capacitance axis gamma and sensitivity s from the reference pair. */
    float sens_c_nominal;     /**< Nominal capacitance sensitivity from the AFE settings, LSB/pF. */
    uint8_t count;            /**< Number of valid entries in @c ch. */
    as8578_app_channel_t ch[AS8578_NUM_CHANNELS]; /**< Measurement channels in AS8578_MEAS_CHANNELS order. */
} as8578_app_result_t;

/**
 * @brief Start the chip and run offset calibration on all channels.
 *
 * Calibrates AS8578_REF_LO_CH, adjusts the shared reference offsets until both reference
 * channels are inside the adjustment window, then calibrates every measurement channel. A
 * measurement channel that misses the calibration target is reported in its @c err and does not
 * fail the start-up; offset adjustment continues from its offsets.
 *
 * @param[out] status Optional, receives STATUS at the end of the chip start-up. May be NULL.
 * @param[out] result Receives the calibration samples and the calibration result per channel in
 *                    @c err; @c ref_cal, @c sens_c_nominal and @c value are not set.
 * @return AS8578_OK, an error of as8578_init(), or an error of the reference channels.
 */
as8578_err_t as8578_app_init(uint16_t *status, as8578_app_result_t *result);

/**
 * @brief Measure all channels once, with offset adjustment, and calculate Cp/Rp.
 *
 * @param[out] result Receives the reference samples and the result of every measurement channel.
 * @return AS8578_OK, or the error of the reference channels. Errors of measurement channels are
 *         reported per channel in @c result->ch[n].err.
 */
as8578_err_t as8578_app_measure(as8578_app_result_t *result);

/**
 * @brief AFE settings used by the application, built from as8578_config.h.
 *
 * @return Pointer to a static, read-only structure.
 */
const as8578_afe_t *as8578_app_afe(void);

#ifdef __cplusplus
}
#endif

#endif /* AS8578_APP_H */
