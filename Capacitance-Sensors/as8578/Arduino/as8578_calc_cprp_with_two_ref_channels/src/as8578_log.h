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
 * @file as8578_log.h
 * @brief Formatted text output and debug log, written through as8578_hal_print().
 *
 * Debug log lines look like "[as8578] E message". AS8578_LOG_LEVEL in as8578_config.h selects
 * the levels that are compiled in; disabled log calls produce no code and their arguments are
 * not evaluated.
 *
 * Formatting uses vsnprintf(). %f needs printf float support in the C library; with newlib-nano,
 * link with -u _printf_float.
 */
#ifndef AS8578_LOG_H
#define AS8578_LOG_H

#include "as8578_config.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AS8578_LOG_LEVEL_OFF  0 /**< No debug log. */
#define AS8578_LOG_LEVEL_ERR  1 /**< Failures, with the values that explain them. */
#define AS8578_LOG_LEVEL_INFO 2 /**< Start-up steps, offset calibration results, offset steps. */
#define AS8578_LOG_LEVEL_DBG  3 /**< Every register access and conversion; changes the timing. */

#if defined(__GNUC__)
#define AS8578_PRINTF_FORMAT(fmt_index, arg_index) __attribute__((format(printf, fmt_index, arg_index)))
#else
#define AS8578_PRINTF_FORMAT(fmt_index, arg_index)
#endif

/**
 * @brief printf-style output through as8578_hal_print().
 *
 * One call writes at most 127 characters; longer output is cut. '\n' ends a line.
 *
 * @param[in] fmt printf format.
 */
void as8578_printf(const char *fmt, ...) AS8578_PRINTF_FORMAT(1, 2);

/**
 * @brief Write one debug log line. Use the AS8578_LOG_* macros instead of calling it directly.
 *
 * @param[in] level Level letter: 'E', 'I' or 'D'.
 * @param[in] fmt   printf format of the message, without line end.
 */
void as8578_log(char level, const char *fmt, ...) AS8578_PRINTF_FORMAT(2, 3);

#define AS8578_LOG_AT(min_level, letter, ...)  \
    do {                                       \
        if (AS8578_LOG_LEVEL >= (min_level)) { \
            as8578_log((letter), __VA_ARGS__); \
        }                                      \
    } while (0)

/** @brief Log a failure. */
#define AS8578_LOG_ERR(...) AS8578_LOG_AT(AS8578_LOG_LEVEL_ERR, 'E', __VA_ARGS__)
/** @brief Log a start-up step or an offset calibration/adjustment result. */
#define AS8578_LOG_INFO(...) AS8578_LOG_AT(AS8578_LOG_LEVEL_INFO, 'I', __VA_ARGS__)
/** @brief Log a register access or conversion. */
#define AS8578_LOG_DBG(...) AS8578_LOG_AT(AS8578_LOG_LEVEL_DBG, 'D', __VA_ARGS__)

#ifdef __cplusplus
}
#endif

#endif /* AS8578_LOG_H */
