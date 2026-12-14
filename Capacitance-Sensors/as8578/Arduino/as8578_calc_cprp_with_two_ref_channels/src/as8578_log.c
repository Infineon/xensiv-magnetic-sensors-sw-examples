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

#include "as8578_log.h"

#include <stdarg.h>
#include <stdio.h>

#include "as8578_hal.h"

#define TEXT_SIZE 128u

static void vprint(const char *fmt, va_list args)
{
    char text[TEXT_SIZE];
    (void)vsnprintf(text, sizeof(text), fmt, args);
    as8578_hal_print(text);
}

void as8578_printf(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vprint(fmt, args);
    va_end(args);
}

void as8578_log(char level, const char *fmt, ...)
{
    as8578_printf("[as8578] %c ", level);
    va_list args;
    va_start(args, fmt);
    vprint(fmt, args);
    va_end(args);
    as8578_hal_print("\n");
}
