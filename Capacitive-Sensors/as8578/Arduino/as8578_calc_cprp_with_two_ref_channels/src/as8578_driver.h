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
 * @file as8578_driver.h
 * @brief AS8578 chip driver: start-up, register access, channel selection, conversion and
 *        Auto Offset Control (AOC).
 *
 * Hardware access goes through as8578_hal.h; pins, frequencies and offset parameters come from
 * as8578_config.h.
 *
 * Auto Offset Control (AOC) has two parts:
 * - Offset calibration, once at start-up (as8578_offset_calibrate()): binary search of the I
 *   offset, then of the Q offset, so that the normalized reading lands on AS8578_OFFSET_CAL_TARGET.
 * - Offset adjustment, in every measurement (as8578_measure(), as8578_measure_pair()): when a
 *   reading is outside AS8578_OFFSET_ADJ_LOW..AS8578_OFFSET_ADJ_HIGH for
 *   AS8578_OFFSET_ADJ_CONSECUTIVE conversions in a row, that offset moves by one code and the
 *   channel is converted again.
 *
 * A higher offset code lowers the ADC reading by about 80 counts.
 */
#ifndef AS8578_DRIVER_H
#define AS8578_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#include "as8578_reg.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Result codes of the driver, calculation and application functions. */
typedef enum {
    AS8578_OK = 0,          /**< Success. */
    AS8578_ERR_ARG,         /**< Invalid argument or configuration. */
    AS8578_ERR_HAL,         /**< A HAL GPIO, SPI or PWM function failed, see as8578_hal.h. */
    AS8578_ERR_EDIV,        /**< EDIV did not keep the written value after the clock start. */
    AS8578_ERR_ID,          /**< Sensor ID is not 0xA431. */
    AS8578_ERR_ADC_TIMEOUT, /**< ADC complete flag not set in time. */
    AS8578_ERR_STATUS,      /**< Fatal diagnostic flag in STATUS, see AS8578_STATUS_FATAL_MASK. */
    AS8578_ERR_OFFSET_CAL,  /**< Offset calibration did not reach target +/- threshold. */
    AS8578_ERR_OFFSET_ADJ,  /**< Offset adjustment hit the offset DAC limit or its attempt limit. */
} as8578_err_t;

/** @brief Register codes of the analog front end, see as8578_reg.h for the values. */
typedef struct {
    uint8_t freq;     /**< FREQ: sensor drive frequency code. */
    uint8_t txv;      /**< TXV: sensor drive voltage code. */
    uint8_t cbg;      /**< CBG: current buffer (trans-impedance) gain code. */
    uint8_t pga;      /**< PGA: PGA gain code. */
    uint8_t sdg;      /**< SDG: VAR_SEN gain code. */
    uint8_t dclk;     /**< DCLK: demodulation clock code. */
    uint8_t adc_ts;   /**< ADCTL[7:6]: settling time code. */
    uint8_t adc_accu; /**< ADCTL[5:4]: accumulation code (4, 8 or 16 samples). */
    uint8_t adc_cs;   /**< ADCTL[3:2]: ADC clock code. */
    bool var_sen;     /**< Drive VAR_SEN (cable shield) with the sensor signal. */
} as8578_afe_t;

/** @brief Result of one conversion. */
typedef struct {
    uint16_t i;       /**< Normalized I: accumulated I data / number of samples, 0..1023. */
    uint16_t q;       /**< Normalized Q: accumulated Q data / number of samples, 0..1023. */
    uint8_t offset_i; /**< I offset DAC code used for this conversion. */
    uint8_t offset_q; /**< Q offset DAC code used for this conversion. */
    uint16_t status;  /**< Full STATUS register read right after the conversion. */
} as8578_sample_t;

/**
 * @brief STATUS flags that invalidate a sample.
 *
 * All flags except PGA1F/PGA2F (I/Q saturation, handled by offset adjustment) and OTPF (not fatal
 * the EDIV erratum).
 */
#define AS8578_STATUS_FATAL_MASK                                                                             \
    (AS8578_STATUS_CBF | AS8578_STATUS_NCLK | AS8578_STATUS_TX2F | AS8578_STATUS_TX1F | AS8578_STATUS_TEST | \
     AS8578_STATUS_OCSEN | AS8578_STATUS_OCSLD | AS8578_STATUS_REGF | AS8578_STATUS_BPFF | AS8578_STATUS_PPSF)

/**
 * @brief Start the chip.
 *
 * Sets up the CS and CLK_E pins and SPI, writes EDIV with CLK_E stopped, starts CLK_E
 * (AS8578_CLK_E_HZ, divided to a 4 MHz MCLK) and verifies EDIV after the OTP reload, retrying up
 * to three times. Then checks the sensor ID, writes the AFE registers, opens all SENx and sets
 * VAR_SEN. Before offset calibration, PGA1F/PGA2F in @p status are expected and not an error.
 *
 * @param[in]  afe    AFE register codes, copied by the driver.
 * @param[out] status Optional, receives the STATUS read at the end of the start-up. May be NULL.
 * @return AS8578_OK, AS8578_ERR_ARG, AS8578_ERR_HAL, AS8578_ERR_EDIV, AS8578_ERR_ID or
 *         AS8578_ERR_STATUS.
 */
as8578_err_t as8578_init(const as8578_afe_t *afe, uint16_t *status);

/**
 * @brief Counterpart of as8578_init(): stop CLK_E and forget the cached channel and offsets.
 *
 * Reads EDIV as the last SPI command, because a 0x90 quick read right before CLK_E stops clears the
 * registers after the next start. as8578_init() must be called again before the next use.
 * Best effort: platform errors are ignored, so it can be used on error paths.
 */
void as8578_deinit(void);

/**
 * @brief Read a register.
 *
 * @param[in]  addr  Read address, for example AS8578_REG_STATUS.
 * @param[out] value Receives the 16-bit register value. May be NULL to discard it.
 * @return AS8578_OK or AS8578_ERR_HAL.
 */
as8578_err_t as8578_read_reg(uint8_t addr, uint16_t *value);

/**
 * @brief Write a register.
 *
 * @param[in] addr  Read address of the register, for example AS8578_REG_FREQ. The driver adds
 *                  AS8578_WRITE_FLAG.
 * @param[in] value 16-bit register value.
 * @return AS8578_OK or AS8578_ERR_HAL.
 */
as8578_err_t as8578_write_reg(uint8_t addr, uint16_t value);

/**
 * @brief Connect channel @p ch to the sensor driver.
 *
 * The previously driven SENx is opened first; if it is unknown (after start-up or a failed
 * write), all other SENx are opened. Nothing is written if @p ch is already driven.
 *
 * @param[in] ch Channel 0..9.
 * @return AS8578_OK, AS8578_ERR_ARG or AS8578_ERR_HAL.
 */
as8578_err_t as8578_select_channel(uint8_t ch);

/**
 * @brief Run one single conversion on a channel, without offset adjustment.
 *
 * Selects @p ch, writes the offsets if they changed, clears latched STATUS flags, starts a single
 * conversion, waits for ADC complete, reads I/Q with the 0x90 quick read and finally STATUS.
 *
 * @param[in]  ch       Channel 0..9.
 * @param[in]  offset_i I offset DAC code.
 * @param[in]  offset_q Q offset DAC code.
 * @param[out] sample   Receives the result. On AS8578_ERR_ADC_TIMEOUT only @c status is valid.
 * @return AS8578_OK, AS8578_ERR_ARG, AS8578_ERR_HAL or AS8578_ERR_ADC_TIMEOUT.
 */
as8578_err_t as8578_convert(uint8_t ch, uint8_t offset_i, uint8_t offset_q, as8578_sample_t *sample);

/**
 * @brief Offset calibration of one channel (AOC part 1, at start-up).
 *
 * Binary search of the I offset over 0..255 with the Q offset at AS8578_OFFSET_CAL_SEED, then
 * binary search of the Q offset, each towards AS8578_OFFSET_CAL_TARGET. The code closest to the
 * target is kept. A final conversion with both offsets is returned in @p sample.
 *
 * @param[in]  ch       Channel 0..9.
 * @param[out] offset_i Calibrated I offset.
 * @param[out] offset_q Calibrated Q offset.
 * @param[out] sample   Receives the final conversion.
 * @return AS8578_OK if I and Q are within AS8578_OFFSET_CAL_TARGET +/- AS8578_OFFSET_CAL_THRESHOLD,
 *         AS8578_ERR_OFFSET_CAL if not (the offsets are still the best found), or AS8578_ERR_ARG,
 *         AS8578_ERR_HAL, AS8578_ERR_ADC_TIMEOUT, AS8578_ERR_STATUS.
 */
as8578_err_t as8578_offset_calibrate(uint8_t ch, uint8_t *offset_i, uint8_t *offset_q, as8578_sample_t *sample);

/**
 * @brief Measure one channel with offset adjustment (AOC part 2).
 *
 * Converts @p ch until I and Q are inside AS8578_OFFSET_ADJ_LOW..AS8578_OFFSET_ADJ_HIGH. An offset
 * moves by one code after AS8578_OFFSET_ADJ_CONSECUTIVE conversions outside the window in a row.
 *
 * @param[in]     ch       Channel 0..9.
 * @param[in,out] offset_i In: current I offset, usually from offset calibration. Out: adjusted I offset.
 * @param[in,out] offset_q In: current Q offset. Out: adjusted Q offset.
 * @param[out]    sample   Receives the last conversion.
 * @return AS8578_OK, AS8578_ERR_OFFSET_ADJ, AS8578_ERR_ARG, AS8578_ERR_HAL,
 *         AS8578_ERR_ADC_TIMEOUT or AS8578_ERR_STATUS.
 */
as8578_err_t as8578_measure(uint8_t ch, uint8_t *offset_i, uint8_t *offset_q, as8578_sample_t *sample);

/**
 * @brief Measure two channels that share one offset pair, with offset adjustment on the pair.
 *
 * Used for the reference channels: with equal offsets, their difference does not depend on the
 * offset DAC step size. Both channels are converted in each round; the shared offsets are
 * adjusted as in as8578_measure() until all four readings are inside the window.
 *
 * @param[in]     ch_a     First channel 0..9.
 * @param[in]     ch_b     Second channel 0..9.
 * @param[in,out] offset_i Shared I offset.
 * @param[in,out] offset_q Shared Q offset.
 * @param[out]    sample_a Receives the last conversion of @p ch_a.
 * @param[out]    sample_b Receives the last conversion of @p ch_b.
 * @return AS8578_OK, AS8578_ERR_OFFSET_ADJ (also when one reading is below and another above the
 *         window, so no shared offset fits), AS8578_ERR_ARG, AS8578_ERR_HAL,
 *         AS8578_ERR_ADC_TIMEOUT or AS8578_ERR_STATUS.
 */
as8578_err_t as8578_measure_pair(uint8_t ch_a, uint8_t ch_b, uint8_t *offset_i, uint8_t *offset_q,
                                 as8578_sample_t *sample_a, as8578_sample_t *sample_b);

/**
 * @brief Short English description of a result code.
 *
 * @param[in] err Result code.
 * @return Static string, never NULL.
 */
const char *as8578_err_str(as8578_err_t err);

#ifdef __cplusplus
}
#endif

#endif /* AS8578_DRIVER_H */
