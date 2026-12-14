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
 * @file as8578_app_print.h
 * @brief Text output of the application: configuration, offset calibration table and measurement
 *        tables. Only prints; all measurement logic is in as8578_app.h.
 */
#ifndef AS8578_APP_PRINT_H
#define AS8578_APP_PRINT_H

#include <stdint.h>

#include "as8578_app.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Print clock, SPI, AFE, reference and offset control settings. */
void as8578_app_print_config(void);

/**
 * @brief Print the result of as8578_app_init().
 *
 * @param[in] err    Return value of as8578_app_init().
 * @param[in] status STATUS from as8578_app_init(), printed on error.
 * @param[in] result Result of as8578_app_init(); the offset calibration table is printed on success.
 */
void as8578_app_print_init(as8578_err_t err, uint16_t status, const as8578_app_result_t *result);

/**
 * @brief Print the result of as8578_app_measure().
 *
 * @param[in] count  Measurement number for the title.
 * @param[in] err    Return value of as8578_app_measure().
 * @param[in] result Result of as8578_app_measure(): the measurement table, or the reference status on error.
 */
void as8578_app_print_measure(uint32_t count, as8578_err_t err, const as8578_app_result_t *result);

#ifdef __cplusplus
}
#endif

#endif /* AS8578_APP_PRINT_H */
