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
 * @file as8578_reg.h
 * @brief AS8578 register map and bit fields (datasheet DS001162 v0-01, chapter 7).
 *
 * SPI frames: register access is 3 bytes [cmd, data_hi, data_lo], MSB first.
 * The write command of a register is its read address | AS8578_WRITE_FLAG.
 * Quick read (0x90) is 5 bytes [0x90, I_hi, I_lo, Q_hi, Q_lo].
 */
#ifndef AS8578_REG_H
#define AS8578_REG_H

#define AS8578_WRITE_FLAG   0x10u
#define AS8578_CMD_READ_IQ  0x90u
#define AS8578_SENSOR_ID    0xA431u
#define AS8578_NUM_CHANNELS 10u

/* Read addresses */
#define AS8578_REG_SENSOR_ID  0x01u /* R   sensor ID, always 0xA431 */
#define AS8578_REG_STATUS     0x02u /* R   diagnostics, cleared on read */
#define AS8578_REG_I_DATA     0x03u /* R   accumulated I data */
#define AS8578_REG_Q_DATA     0x04u /* R   accumulated Q data */
#define AS8578_REG_ADC_STATUS 0x05u /* R   ADC complete flag */
#define AS8578_REG_EDIV       0x20u /* RW  CLK_E divider */
#define AS8578_REG_FREQ       0x21u /* RW  sensor drive frequency */
#define AS8578_REG_TXV        0x22u /* RW  sensor drive voltage */
#define AS8578_REG_MUX        0x23u /* RW  SENx MUX control */
#define AS8578_REG_SDG        0x24u /* RW  VAR_SEN gain */
#define AS8578_REG_CBG        0x25u /* RW  current buffer gain */
#define AS8578_REG_DCLK       0x26u /* RW  demodulation clock */
#define AS8578_REG_PGA        0x27u /* RW  PGA gain */
#define AS8578_REG_OFFSET_I   0x28u /* RW  I-channel offset DAC */
#define AS8578_REG_OFFSET_Q   0x29u /* RW  Q-channel offset DAC */
#define AS8578_REG_ADCTL      0x2Au /* RW  ADC control */
#define AS8578_REG_BLANK      0x2Bu /* RW  diagnostic blanking counter */
#define AS8578_REG_DIAG_MUX   0x2Cu /* RW  pin-to-pin short diagnostic MUX */

/* STATUS (0x02) */
#define AS8578_STATUS_CBF          (1u << 0)  /* current buffer out of range */
#define AS8578_STATUS_NCLK         (1u << 1)  /* CLK_E missing or invalid */
#define AS8578_STATUS_PGA2F        (1u << 2)  /* Q channel saturated */
#define AS8578_STATUS_PGA1F        (1u << 3)  /* I channel saturated */
#define AS8578_STATUS_TX2F         (1u << 4)  /* VAR_SEN driver out of range */
#define AS8578_STATUS_TX1F         (1u << 5)  /* sensor driver out of range */
#define AS8578_STATUS_TEST         (1u << 6)  /* internal use */
#define AS8578_STATUS_OCSEN        (1u << 7)  /* sensor driver overcurrent */
#define AS8578_STATUS_OCSLD        (1u << 8)  /* VAR_SEN driver overcurrent */
#define AS8578_STATUS_REGF         (1u << 9)  /* VREG out of range */
#define AS8578_STATUS_BPFF         (1u << 10) /* band-pass filter out of range */
#define AS8578_STATUS_PPSF         (1u << 11) /* pin-to-pin short */
#define AS8578_STATUS_OTPF         (1u << 12) /* OTP signature error */
#define AS8578_STATUS_FLAGS_MASK   0x1FFFu    /* all diagnostic flags, without R_EDIV */
#define AS8578_STATUS_R_EDIV_SHIFT 13u
#define AS8578_STATUS_R_EDIV_MASK  (0x7u << 13)

/* EDIV (0x20/0x30): code = 12 - divide factor, for factors 1..12 */
#define AS8578_EDIV_MASK      0x000Fu
#define AS8578_EDIV_CODE(div) (12u - (div))
#define AS8578_MCLK_HZ        4000000u /* required MCLK = CLK_E / divide factor */

/* FREQ (0x21/0x31) */
#define AS8578_FREQ_45_45_KHZ 0u
#define AS8578_FREQ_71_43_KHZ 1u
#define AS8578_FREQ_100_KHZ   2u
#define AS8578_FREQ_125_KHZ   3u

/* TXV (0x22/0x32) */
#define AS8578_TXV_0V  0u
#define AS8578_TXV_0V5 1u
#define AS8578_TXV_1V0 2u

/* MUX (0x23/0x33): SEN[5:2], MODE[1:0] */
#define AS8578_MUX_MODE_OPEN   0u
#define AS8578_MUX_MODE_DRIVER 1u
#define AS8578_MUX_MODE_CM_5K  2u
#define AS8578_MUX_MODE_NOP    3u
#define AS8578_MUX_SEL_VAR_SEN 11u
#define AS8578_MUX(sel, mode)  ((uint8_t)(((sel) << 2) | (mode)))

/* SDG (0x24/0x34): VAR_SEN amplitude relative to the sensor driver */
#define AS8578_SDG_1_00 0u
#define AS8578_SDG_0_95 1u
#define AS8578_SDG_0_90 2u
#define AS8578_SDG_0_85 3u

/* CBG (0x25/0x35): trans-impedance gain */
#define AS8578_CBG_18K  0u
#define AS8578_CBG_9K   1u
#define AS8578_CBG_4K5  2u
#define AS8578_CBG_2K25 3u

/* DCLK (0x26/0x36) */
#define AS8578_DCLK_I_Q     0u
#define AS8578_DCLK_Q_I     1u
#define AS8578_DCLK_I_Q_180 2u
#define AS8578_DCLK_Q_I_180 3u

/* PGA (0x27/0x37) */
#define AS8578_PGA_36    0u
#define AS8578_PGA_24    1u
#define AS8578_PGA_16    2u
#define AS8578_PGA_10_67 3u
#define AS8578_PGA_7_11  4u
#define AS8578_PGA_4_74  5u
#define AS8578_PGA_3_16  6u
#define AS8578_PGA_2_11  7u

/* OFFSET_I/Q (0x28/0x38, 0x29/0x39): +1 code lowers the ADC input by 80 counts */
#define AS8578_OFFSET_MAX    255u
#define AS8578_OFFSET_COUNTS 80

/* ADCTL (0x2A/0x3A): TS[7:6], ACCU[5:4], CS[3:2], STATE[1:0] */
#define AS8578_ADCTL_TS_400US             0u
#define AS8578_ADCTL_TS_576US             1u
#define AS8578_ADCTL_TS_664US             2u
#define AS8578_ADCTL_ACCU_4               0u
#define AS8578_ADCTL_ACCU_8               1u
#define AS8578_ADCTL_ACCU_16              2u
#define AS8578_ADCTL_CS_250KHZ            0u
#define AS8578_ADCTL_CS_500KHZ            1u
#define AS8578_ADCTL_CS_1000KHZ           2u
#define AS8578_ADCTL_STATE_RESET          0u
#define AS8578_ADCTL_STATE_SINGLE         1u
#define AS8578_ADCTL_STATE_CONT           2u
#define AS8578_ADCTL_STATE_STOP           3u
#define AS8578_ADCTL(ts, accu, cs, state) ((uint8_t)(((ts) << 6) | ((accu) << 4) | ((cs) << 2) | (state)))

/* ADC_STATUS (0x05) */
#define AS8578_ADC_STATUS_COMPLETE (1u << 0)

/* I/Q data (0x03/0x04): 12..14 bit accumulated value */
#define AS8578_IQ_MASK 0x3FFFu

/* BLANK (0x2B/0x3B) */
#define AS8578_BLANK_MASK 0x003Fu

/* DIAG_MUX (0x2C/0x3C): MINUS[7:4], PLUS[3:0]; 0xF = not connected */
#define AS8578_DIAG_MUX(minus, plus) ((uint8_t)(((minus) << 4) | (plus)))
#define AS8578_DIAG_MUX_OFF          0xFFu

#endif /* AS8578_REG_H */
