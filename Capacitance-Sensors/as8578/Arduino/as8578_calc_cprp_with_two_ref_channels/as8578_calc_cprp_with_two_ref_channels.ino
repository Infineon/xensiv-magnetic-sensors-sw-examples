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

/*
 * AS8578 sample code for the Arduino UNO R4 WiFi and the AS8578 Sensor Board.
 * Pins: src/as8578_hal_unor4.cpp. Measurement settings: src/as8578_config.h.
 */
#include "src/as8578_app.h"
#include "src/as8578_app_print.h"

#define SERIAL_BAUD       2000000u
#define MEASURE_PERIOD_MS 1000u
#define RETRY_PERIOD_MS   2000u

void setup()
{
    Serial.begin(SERIAL_BAUD);
}

void loop()
{
    static bool ready;
    static uint32_t count;
    as8578_app_result_t result = {};

    if (!ready) {
        as8578_app_print_config();
        uint16_t status = 0;
        as8578_err_t err = as8578_app_init(&status, &result);
        as8578_app_print_init(err, status, &result);
        ready = (err == AS8578_OK);
        delay(ready ? MEASURE_PERIOD_MS : RETRY_PERIOD_MS);
        return;
    }

    as8578_err_t err = as8578_app_measure(&result);
    as8578_app_print_measure(++count, err, &result);
    if (err != AS8578_OK) {
        as8578_deinit();
        ready = false;
        delay(RETRY_PERIOD_MS);
        return;
    }
    delay(MEASURE_PERIOD_MS);
}
