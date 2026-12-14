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
 * @file as8578_config.h
 * @brief Board and measurement configuration. Every value can be overridden with -D.
 *
 * Defaults match the AS8578 Sensor Board.
 */
#ifndef AS8578_CONFIG_H
#define AS8578_CONFIG_H

#include "as8578_reg.h"

/* ---- SPI and CLK_E frequencies; the pins are set in the HAL implementation ---- */
#ifndef AS8578_SPI_HZ
#define AS8578_SPI_HZ 1000000u
#endif
#ifndef AS8578_CLK_E_HZ
#define AS8578_CLK_E_HZ 8000000u /* must be an integer multiple (1..12) of 4 MHz */
#endif

/* ---- Reference channels ---- */
/* Effective SEN7/SEN9 capacitance at the pin, including PCB parasitics; measure per board. */
#ifndef AS8578_REF_LO_CH
#define AS8578_REF_LO_CH 7u
#endif
#ifndef AS8578_REF_HI_CH
#define AS8578_REF_HI_CH 9u
#endif
#ifndef AS8578_REF_LO_PF
#define AS8578_REF_LO_PF 142.2f
#endif
#ifndef AS8578_REF_HI_PF
#define AS8578_REF_HI_PF 173.2f
#endif

/* Channels converted to Cp/Rp in every measurement. */
#ifndef AS8578_MEAS_CHANNELS
#define AS8578_MEAS_CHANNELS {0, 1, 2, 3, 4, 5, 6, 8}
#endif

/* Load on SEN0..SEN9 of the AS8578 Sensor Board, printed next to the result; every SENx also has an ESD diode. */
#ifndef AS8578_BOARD_LOADS
#define AS8578_BOARD_LOADS {"open", "open", "120p||121k", "120p||121k", "11k", "10k", "8.25k", "120p", "130p", "150p"}
#endif

/* Debug log level, see as8578_log.h: 0 off, 1 errors, 2 info, 3 every register access. */
#ifndef AS8578_LOG_LEVEL
#define AS8578_LOG_LEVEL 1
#endif

/* ---- Analog front end, shared by reference and measurement channels ---- */
#ifndef AS8578_CFG_FREQ
#define AS8578_CFG_FREQ AS8578_FREQ_125_KHZ
#endif
#ifndef AS8578_CFG_TXV
#define AS8578_CFG_TXV AS8578_TXV_1V0
#endif
#ifndef AS8578_CFG_CBG
#define AS8578_CFG_CBG AS8578_CBG_18K
#endif
#ifndef AS8578_CFG_PGA
#define AS8578_CFG_PGA AS8578_PGA_36
#endif
#ifndef AS8578_CFG_SDG
#define AS8578_CFG_SDG AS8578_SDG_1_00
#endif
#ifndef AS8578_CFG_DCLK
#define AS8578_CFG_DCLK AS8578_DCLK_I_Q_180
#endif
#ifndef AS8578_CFG_ADC_TS
#define AS8578_CFG_ADC_TS AS8578_ADCTL_TS_400US
#endif
#ifndef AS8578_CFG_ADC_ACCU
#define AS8578_CFG_ADC_ACCU AS8578_ADCTL_ACCU_16
#endif
#ifndef AS8578_CFG_ADC_CS
#define AS8578_CFG_ADC_CS AS8578_ADCTL_CS_250KHZ
#endif
#ifndef AS8578_CFG_VAR_SEN
#define AS8578_CFG_VAR_SEN 1 /* drive VAR_SEN (cable shield) */
#endif

/* ---- Auto Offset Control (AOC), on the normalized 10-bit I/Q values ---- */
/* Part 1, offset calibration at start-up: binary search towards the target. */
#ifndef AS8578_OFFSET_CAL_TARGET
#define AS8578_OFFSET_CAL_TARGET 400u
#endif
#ifndef AS8578_OFFSET_CAL_THRESHOLD
#define AS8578_OFFSET_CAL_THRESHOLD 80u /* calibration passes when I and Q are within target +/- threshold */
#endif
#ifndef AS8578_OFFSET_CAL_SEED
#define AS8578_OFFSET_CAL_SEED 128u /* Q offset while the I offset is searched */
#endif
/* Part 2, offset adjustment during measurement: one-code offset steps to stay inside the window. */
#ifndef AS8578_OFFSET_ADJ_LOW
#define AS8578_OFFSET_ADJ_LOW 250u
#endif
#ifndef AS8578_OFFSET_ADJ_HIGH
#define AS8578_OFFSET_ADJ_HIGH 750u
#endif
#ifndef AS8578_OFFSET_ADJ_CONSECUTIVE
#define AS8578_OFFSET_ADJ_CONSECUTIVE 2u /* conversions outside the window before an offset moves */
#endif

#endif /* AS8578_CONFIG_H */
