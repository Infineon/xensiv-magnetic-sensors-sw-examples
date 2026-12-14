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

/* as8578_hal.h for the Arduino UNO R4 WiFi (Renesas RA4M1). */
#include <Arduino.h>
#include <SPI.h>
#include <pwm.h>

#include "as8578_hal.h"

/* Wiring to the AS8578 Sensor Board. */
#define PIN_CS  10 /* D10 -> J15.3 NSS */
#define PIN_CLK 9  /* D9 -> J15.1 INOUT1 -> R20 1 kOhm -> CLK_E */

static SPISettings s_spi_settings;
static PwmOut s_pwm(PIN_CLK);
static bool s_pwm_running;

int as8578_hal_cs_init(bool level)
{
    pinMode(PIN_CS, OUTPUT);
    digitalWrite(PIN_CS, level ? HIGH : LOW);
    return 0;
}

int as8578_hal_cs_write(bool level)
{
    digitalWrite(PIN_CS, level ? HIGH : LOW);
    return 0;
}

int as8578_hal_spi_init(uint32_t hz)
{
    s_spi_settings = SPISettings(hz, MSBFIRST, SPI_MODE0);
    SPI.begin();
    return 0;
}

int as8578_hal_spi_transfer(const uint8_t *tx, uint8_t *rx, size_t len)
{
    SPI.beginTransaction(s_spi_settings);
    for (size_t n = 0; n < len; n++) {
        rx[n] = SPI.transfer(tx[n]);
    }
    SPI.endTransaction();
    return 0;
}

/* The GPT timer counts PCLKD (48 MHz), so hz must divide it exactly. */
int as8578_hal_clk_start(uint32_t hz)
{
    if (s_pwm_running) {
        return 0;
    }
    uint32_t pclk_hz = R_FSP_SystemClockHzGet(FSP_PRIV_CLOCK_PCLKD);
    uint32_t period = hz ? pclk_hz / hz : 0u;
    if (period < 2u || period * hz != pclk_hz) {
        return -1;
    }
    if (!s_pwm.begin(period, period / 2u, true, TIMER_SOURCE_DIV_1)) {
        s_pwm.end();
        return -1;
    }
    s_pwm_running = true;
    return 0;
}

int as8578_hal_clk_stop(void)
{
    if (s_pwm_running) {
        s_pwm.end();
        s_pwm_running = false;
    }
    pinMode(PIN_CLK, OUTPUT);
    digitalWrite(PIN_CLK, LOW);
    return 0;
}

void as8578_hal_delay_us(uint32_t us)
{
    delayMicroseconds(us);
}

/* UART::write(uint8_t *, size_t) sends a block in one FSP call; byte-wise writes reach only ~80 % of 2 Mbaud. */
void as8578_hal_print(const char *text)
{
    uint8_t block[64];
    size_t len = 0;
    for (; *text != '\0'; text++) {
        if (len + 2u > sizeof(block)) {
            Serial.write(block, len);
            len = 0;
        }
        if (*text == '\n') {
            block[len++] = '\r';
        }
        block[len++] = (uint8_t)*text;
    }
    if (len > 0u) {
        Serial.write(block, len);
    }
}
