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
 * @file as8578_hal.h
 * @brief Hardware abstraction layer: chip select, SPI, CLK_E, timing and text output.
 *
 * Implemented by the user for the target board, typically on top of the vendor HAL or SDK. The
 * implementation knows which MCU pins carry NSS and CLK_E; the driver never sees pin numbers.
 * The functions contain no AS8578 protocol knowledge: chip select polarity, clock sequencing and
 * register access are handled in the driver. To move the sample to another board, implement this
 * file for it.
 */
#ifndef AS8578_HAL_H
#define AS8578_HAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Configure the NSS (chip select) pin as push-pull output and set its level.
 *
 * @param[in] level Initial output level, true = high.
 * @return 0 on success, non-zero on failure.
 */
int as8578_hal_cs_init(bool level);

/**
 * @brief Set the level of the NSS pin configured by as8578_hal_cs_init().
 *
 * @param[in] level Output level, true = high.
 * @return 0 on success, non-zero on failure.
 */
int as8578_hal_cs_write(bool level);

/**
 * @brief Initialize the SPI controller.
 *
 * SPI mode 0 (clock idle low, data sampled on the rising edge), MSB first, 8-bit frames.
 * The chip select is not part of the SPI interface; the driver drives it as a GPIO.
 *
 * @param[in] hz SPI clock frequency in Hz. The AS8578 supports up to 8 MHz.
 * @return 0 on success, non-zero on failure.
 */
int as8578_hal_spi_init(uint32_t hz);

/**
 * @brief Full-duplex SPI transfer.
 *
 * Sends @p len bytes from @p tx and stores the bytes received at the same time in @p rx.
 * Blocks until all bytes are transferred. Does not touch the chip select.
 *
 * @param[in]  tx  Bytes to send, @p len bytes.
 * @param[out] rx  Buffer for the received bytes, @p len bytes. May not overlap @p tx.
 * @param[in]  len Number of bytes.
 * @return 0 on success, non-zero on failure (for example a bus error or timeout). The driver
 *         still releases the chip select after a failed transfer.
 */
int as8578_hal_spi_transfer(const uint8_t *tx, uint8_t *rx, size_t len);

/**
 * @brief Start a 50 % duty square wave on the CLK_E pin.
 *
 * Calling it again while the clock is running is allowed and does nothing.
 *
 * @param[in] hz Output frequency in Hz.
 * @return 0 on success, non-zero if the board cannot generate exactly @p hz.
 */
int as8578_hal_clk_start(uint32_t hz);

/**
 * @brief Stop the CLK_E square wave and hold the pin low as a push-pull output.
 *
 * Also called before the first as8578_hal_clk_start(), to put the pin in a defined state.
 *
 * @return 0 on success, non-zero on failure.
 */
int as8578_hal_clk_stop(void);

/**
 * @brief Wait for at least @p us microseconds, the only time base of the driver.
 *
 * The driver builds its millisecond delays and the ADC poll timeout from this function and calls
 * it with values up to 1000. Waiting longer than requested is allowed, so the implementation may
 * busy-wait, sleep or yield to an RTOS. CLK_E must keep running while waiting.
 *
 * @param[in] us Delay in microseconds, 1..1000.
 */
void as8578_hal_delay_us(uint32_t us);

/**
 * @brief Write text to the console or debug output.
 *
 * Used for the printed tables (as8578_app_print.h) and the debug log (as8578_log.h). '\n' ends a
 * line; translate it if the output needs "\r\n". May do nothing if the platform has no output.
 *
 * @param[in] text Zero-terminated text.
 */
void as8578_hal_print(const char *text);

#ifdef __cplusplus
}
#endif

#endif /* AS8578_HAL_H */
