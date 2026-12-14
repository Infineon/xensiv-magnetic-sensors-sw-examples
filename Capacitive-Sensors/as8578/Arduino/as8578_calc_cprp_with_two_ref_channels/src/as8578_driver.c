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

#include "as8578_driver.h"

#include "as8578_config.h"
#include "as8578_log.h"
#include "as8578_hal.h"

#define EDIV_ATTEMPTS      3u
#define EDIV_FIRST_READ_MS 3u
#define EDIV_SETTLE_MS     20u /* OTP reload takes < 8190 MCLK cycles, also at the default divider 12 */
#define ID_ATTEMPTS        10u
#define ID_RETRY_MS        1u
#define STATUS_SETTLE_MS   5u
#define ADC_TIMEOUT_US     10000u
#define ADC_POLL_US        100u
/* Enough for a full 0..255 sweep plus the consecutive-count delay. */
#define OFFSET_ADJ_MAX_ATTEMPTS (256u + AS8578_OFFSET_ADJ_CONSECUTIVE - 1u)

#define RETURN_IF_ERROR(expr)       \
    do {                            \
        as8578_err_t err_ = (expr); \
        if (err_ != AS8578_OK) {    \
            return err_;            \
        }                           \
    } while (0)

static as8578_afe_t s_afe;
static int s_channel = -1;
static int s_offset_i = -1;
static int s_offset_q = -1;

static void delay_ms(uint32_t ms)
{
    while (ms-- > 0u) {
        as8578_hal_delay_us(1000u);
    }
}

/* One SPI frame; the AS8578 chip select is active high. CS is released even if the transfer fails. */
static as8578_err_t spi_frame(const uint8_t *tx, uint8_t *rx, size_t len)
{
    if (as8578_hal_cs_write(true) != 0) {
        AS8578_LOG_ERR("hal: CS assert failed");
        return AS8578_ERR_HAL;
    }
    int transfer = as8578_hal_spi_transfer(tx, rx, len);
    int release = as8578_hal_cs_write(false);
    if (transfer != 0 || release != 0) {
        AS8578_LOG_ERR("hal: SPI transfer %d, CS release %d", transfer, release);
        return AS8578_ERR_HAL;
    }
    return AS8578_OK;
}

static as8578_err_t clk_start(void)
{
    if (as8578_hal_clk_start(AS8578_CLK_E_HZ) != 0) {
        AS8578_LOG_ERR("hal: CLK_E %lu Hz start failed", (unsigned long)AS8578_CLK_E_HZ);
        return AS8578_ERR_HAL;
    }
    return AS8578_OK;
}

static as8578_err_t clk_stop(void)
{
    if (as8578_hal_clk_stop() != 0) {
        AS8578_LOG_ERR("hal: CLK_E stop failed");
        return AS8578_ERR_HAL;
    }
    return AS8578_OK;
}

as8578_err_t as8578_read_reg(uint8_t addr, uint16_t *value)
{
    const uint8_t tx[3] = {addr, 0, 0};
    uint8_t rx[3];
    RETURN_IF_ERROR(spi_frame(tx, rx, sizeof(tx)));
    uint16_t v = (uint16_t)((rx[1] << 8) | rx[2]);
    AS8578_LOG_DBG("rd 0x%02X -> 0x%04X", addr, v);
    if (value != NULL) {
        *value = v;
    }
    return AS8578_OK;
}

as8578_err_t as8578_write_reg(uint8_t addr, uint16_t value)
{
    const uint8_t tx[3] = {(uint8_t)(addr | AS8578_WRITE_FLAG), (uint8_t)(value >> 8), (uint8_t)value};
    uint8_t rx[3];
    AS8578_LOG_DBG("wr 0x%02X <- 0x%04X", addr, value);
    return spi_frame(tx, rx, sizeof(tx));
}

static as8578_err_t read_iq(uint16_t *i_raw, uint16_t *q_raw)
{
    const uint8_t tx[5] = {AS8578_CMD_READ_IQ, 0, 0, 0, 0};
    uint8_t rx[5];
    RETURN_IF_ERROR(spi_frame(tx, rx, sizeof(tx)));
    /* Occasional all-zero quick reads were seen on AS8579; one retry recovers them. */
    if (!rx[1] && !rx[2] && !rx[3] && !rx[4]) {
        AS8578_LOG_INFO("all-zero I/Q quick read, retrying");
        RETURN_IF_ERROR(spi_frame(tx, rx, sizeof(tx)));
    }
    *i_raw = (uint16_t)((rx[1] << 8) | rx[2]) & AS8578_IQ_MASK;
    *q_raw = (uint16_t)((rx[3] << 8) | rx[4]) & AS8578_IQ_MASK;
    return AS8578_OK;
}

static uint16_t accu_factor(uint8_t accu)
{
    static const uint8_t factor[4] = {4, 8, 16, 4};
    return factor[accu & 0x3u];
}

static as8578_err_t start_clock(void)
{
    uint32_t div = AS8578_CLK_E_HZ / AS8578_MCLK_HZ;
    if (div < 1u || div > 12u || div * AS8578_MCLK_HZ != AS8578_CLK_E_HZ) {
        return AS8578_ERR_ARG;
    }
    uint16_t code = (uint16_t)AS8578_EDIV_CODE(div);

    for (uint32_t attempt = 0; attempt < EDIV_ATTEMPTS; attempt++) {
        RETURN_IF_ERROR(clk_stop());
        /* No SPI command is allowed between the EDIV write and the CLK_E start (AS8579 erratum). */
        RETURN_IF_ERROR(as8578_write_reg(AS8578_REG_EDIV, code));
        RETURN_IF_ERROR(clk_start());
        /* A reverted EDIV may only show after the next SPI access, so check with a second read. */
        delay_ms(EDIV_FIRST_READ_MS);
        RETURN_IF_ERROR(as8578_read_reg(AS8578_REG_EDIV, NULL));
        delay_ms(EDIV_SETTLE_MS);
        uint16_t ediv;
        RETURN_IF_ERROR(as8578_read_reg(AS8578_REG_EDIV, &ediv));
        if ((ediv & AS8578_EDIV_MASK) == code) {
            AS8578_LOG_INFO("EDIV 0x%02X ok, attempt %lu", code, (unsigned long)(attempt + 1u));
            return AS8578_OK;
        }
        AS8578_LOG_INFO("EDIV read 0x%02X, expected 0x%02X, attempt %lu", ediv & AS8578_EDIV_MASK, code,
                        (unsigned long)(attempt + 1u));
    }
    AS8578_LOG_ERR("EDIV not kept after %u attempts", EDIV_ATTEMPTS);
    (void)clk_stop();
    return AS8578_ERR_EDIV;
}

as8578_err_t as8578_init(const as8578_afe_t *afe, uint16_t *status)
{
    if (afe == NULL) {
        return AS8578_ERR_ARG;
    }
    s_afe = *afe;
    s_channel = -1;
    s_offset_i = -1;
    s_offset_q = -1;

    if (as8578_hal_cs_init(false) != 0 || as8578_hal_spi_init(AS8578_SPI_HZ) != 0) {
        AS8578_LOG_ERR("hal: CS or SPI init failed");
        return AS8578_ERR_HAL;
    }

    RETURN_IF_ERROR(start_clock());

    uint16_t id = 0;
    for (uint32_t attempt = 0; attempt < ID_ATTEMPTS && id != AS8578_SENSOR_ID; attempt++) {
        if (attempt > 0u) {
            delay_ms(ID_RETRY_MS);
        }
        RETURN_IF_ERROR(as8578_read_reg(AS8578_REG_SENSOR_ID, &id));
    }
    if (id != AS8578_SENSOR_ID) {
        AS8578_LOG_ERR("sensor ID 0x%04X, expected 0x%04X", id, AS8578_SENSOR_ID);
        return AS8578_ERR_ID;
    }

    const struct {
        uint8_t addr;
        uint16_t value;
    } regs[] = {
        {AS8578_REG_FREQ, s_afe.freq},
        {AS8578_REG_TXV, s_afe.txv},
        {AS8578_REG_SDG, s_afe.sdg},
        {AS8578_REG_CBG, s_afe.cbg},
        {AS8578_REG_DCLK, s_afe.dclk},
        {AS8578_REG_PGA, s_afe.pga},
        {AS8578_REG_BLANK, AS8578_BLANK_MASK},
        {AS8578_REG_DIAG_MUX, AS8578_DIAG_MUX_OFF},
        {AS8578_REG_ADCTL, AS8578_ADCTL(s_afe.adc_ts, s_afe.adc_accu, s_afe.adc_cs, AS8578_ADCTL_STATE_RESET)},
        {AS8578_REG_MUX,
         AS8578_MUX(AS8578_MUX_SEL_VAR_SEN, s_afe.var_sen ? AS8578_MUX_MODE_DRIVER : AS8578_MUX_MODE_OPEN)},
    };
    for (size_t n = 0; n < sizeof(regs) / sizeof(regs[0]); n++) {
        RETURN_IF_ERROR(as8578_write_reg(regs[n].addr, regs[n].value));
    }
    for (uint8_t ch = 0; ch < AS8578_NUM_CHANNELS; ch++) {
        RETURN_IF_ERROR(as8578_write_reg(AS8578_REG_MUX, AS8578_MUX(ch, AS8578_MUX_MODE_OPEN)));
    }

    /* The first read clears flags latched before CLK_E and the AFE settled. */
    RETURN_IF_ERROR(as8578_read_reg(AS8578_REG_STATUS, NULL));
    delay_ms(STATUS_SETTLE_MS);
    /* Measured on the AS8578 Sensor Board: a STATUS read directly after another STATUS read returns no flags. */
    RETURN_IF_ERROR(as8578_read_reg(AS8578_REG_SENSOR_ID, NULL));
    uint16_t st;
    RETURN_IF_ERROR(as8578_read_reg(AS8578_REG_STATUS, &st));
    if (status != NULL) {
        *status = st;
    }
    if (st & AS8578_STATUS_FATAL_MASK) {
        AS8578_LOG_ERR("init STATUS 0x%04X, fatal flags 0x%04X", st, st & AS8578_STATUS_FATAL_MASK);
        return AS8578_ERR_STATUS;
    }
    AS8578_LOG_INFO("init done, STATUS 0x%04X", st);
    return AS8578_OK;
}

void as8578_deinit(void)
{
    /* A trailing 0x90 before CLK_E stops clears the registers after the next start. */
    (void)as8578_read_reg(AS8578_REG_EDIV, NULL);
    (void)clk_stop();
    s_channel = -1;
    s_offset_i = -1;
    s_offset_q = -1;
}

as8578_err_t as8578_select_channel(uint8_t ch)
{
    if (ch >= AS8578_NUM_CHANNELS) {
        return AS8578_ERR_ARG;
    }
    if (s_channel == (int)ch) {
        return AS8578_OK;
    }
    int previous = s_channel;
    s_channel = -1;
    /* With an unknown previous channel (start-up or a failed write), open all others. */
    for (uint8_t other = 0; other < AS8578_NUM_CHANNELS; other++) {
        if (other != ch && (previous < 0 || other == (uint8_t)previous)) {
            RETURN_IF_ERROR(as8578_write_reg(AS8578_REG_MUX, AS8578_MUX(other, AS8578_MUX_MODE_OPEN)));
        }
    }
    RETURN_IF_ERROR(as8578_write_reg(AS8578_REG_MUX, AS8578_MUX(ch, AS8578_MUX_MODE_DRIVER)));
    s_channel = ch;
    return AS8578_OK;
}

/* Write an offset DAC only when it changed; a failed write leaves the cached value unknown. */
static as8578_err_t write_offset(uint8_t addr, int *cache, uint8_t value)
{
    if (*cache == (int)value) {
        return AS8578_OK;
    }
    *cache = -1;
    RETURN_IF_ERROR(as8578_write_reg(addr, value));
    *cache = value;
    return AS8578_OK;
}

as8578_err_t as8578_convert(uint8_t ch, uint8_t offset_i, uint8_t offset_q, as8578_sample_t *sample)
{
    if (ch >= AS8578_NUM_CHANNELS || sample == NULL) {
        return AS8578_ERR_ARG;
    }

    RETURN_IF_ERROR(as8578_select_channel(ch));
    RETURN_IF_ERROR(write_offset(AS8578_REG_OFFSET_I, &s_offset_i, offset_i));
    RETURN_IF_ERROR(write_offset(AS8578_REG_OFFSET_Q, &s_offset_q, offset_q));
    sample->offset_i = offset_i;
    sample->offset_q = offset_q;

    /* Drop flags latched while switching the channel. */
    RETURN_IF_ERROR(as8578_read_reg(AS8578_REG_STATUS, NULL));
    uint8_t adctl = AS8578_ADCTL(s_afe.adc_ts, s_afe.adc_accu, s_afe.adc_cs, AS8578_ADCTL_STATE_RESET);
    RETURN_IF_ERROR(as8578_write_reg(AS8578_REG_ADCTL, adctl));
    RETURN_IF_ERROR(as8578_write_reg(AS8578_REG_ADCTL, adctl | AS8578_ADCTL_STATE_SINGLE));

    /* Each poll takes at least ADC_POLL_US, so the timeout is at least ADC_TIMEOUT_US. */
    for (uint32_t poll = 0;; poll++) {
        uint16_t adc_status;
        RETURN_IF_ERROR(as8578_read_reg(AS8578_REG_ADC_STATUS, &adc_status));
        if (adc_status & AS8578_ADC_STATUS_COMPLETE) {
            break;
        }
        if (poll >= ADC_TIMEOUT_US / ADC_POLL_US) {
            RETURN_IF_ERROR(as8578_read_reg(AS8578_REG_STATUS, &sample->status));
            AS8578_LOG_ERR("SEN%u: ADC timeout, ADC_STATUS 0x%04X, STATUS 0x%04X", ch, adc_status, sample->status);
            return AS8578_ERR_ADC_TIMEOUT;
        }
        as8578_hal_delay_us(ADC_POLL_US);
    }

    uint16_t i_raw;
    uint16_t q_raw;
    RETURN_IF_ERROR(read_iq(&i_raw, &q_raw));
    /* STATUS after 0x90: covers a CLK_E stop without as8578_deinit(), e.g. an MCU reset. */
    RETURN_IF_ERROR(as8578_read_reg(AS8578_REG_STATUS, &sample->status));
    sample->i = (uint16_t)(i_raw / accu_factor(s_afe.adc_accu));
    sample->q = (uint16_t)(q_raw / accu_factor(s_afe.adc_accu));
    AS8578_LOG_DBG("SEN%u: I %u Q %u offI %u offQ %u STATUS 0x%04X", ch, sample->i, sample->q, offset_i, offset_q,
                   sample->status);
    return AS8578_OK;
}

/* ---- Offset calibration (AOC part 1) ---- */

static uint16_t distance(uint16_t a, uint16_t b)
{
    return (uint16_t)(a > b ? a - b : b - a);
}

/* Binary search of one offset; a higher offset code lowers the reading. Keeps the code closest to the target. */
static as8578_err_t calibrate_axis(uint8_t ch, bool q_axis, uint8_t *offset_i, uint8_t *offset_q,
                                   as8578_sample_t *sample)
{
    uint8_t *offset = q_axis ? offset_q : offset_i;
    int32_t low = 0;
    int32_t high = AS8578_OFFSET_MAX;
    uint8_t best = *offset;
    uint16_t best_distance = UINT16_MAX;

    while (low <= high) {
        *offset = (uint8_t)((low + high) / 2);
        as8578_err_t err = as8578_convert(ch, *offset_i, *offset_q, sample);
        if (err != AS8578_OK) {
            return err;
        }
        uint16_t value = q_axis ? sample->q : sample->i;
        if (distance(value, AS8578_OFFSET_CAL_TARGET) < best_distance) {
            best_distance = distance(value, AS8578_OFFSET_CAL_TARGET);
            best = *offset;
        }
        if (value > AS8578_OFFSET_CAL_TARGET) {
            low = *offset + 1;
        } else {
            high = *offset - 1;
        }
    }
    *offset = best;
    return AS8578_OK;
}

as8578_err_t as8578_offset_calibrate(uint8_t ch, uint8_t *offset_i, uint8_t *offset_q, as8578_sample_t *sample)
{
    if (offset_i == NULL || offset_q == NULL) {
        return AS8578_ERR_ARG;
    }
    *offset_q = AS8578_OFFSET_CAL_SEED;
    as8578_err_t err = calibrate_axis(ch, false, offset_i, offset_q, sample);
    if (err == AS8578_OK) {
        err = calibrate_axis(ch, true, offset_i, offset_q, sample);
    }
    if (err == AS8578_OK) {
        err = as8578_convert(ch, *offset_i, *offset_q, sample);
    }
    if (err != AS8578_OK) {
        return err;
    }
    if (sample->status & AS8578_STATUS_FATAL_MASK) {
        err = AS8578_ERR_STATUS;
    } else if (distance(sample->i, AS8578_OFFSET_CAL_TARGET) > AS8578_OFFSET_CAL_THRESHOLD ||
               distance(sample->q, AS8578_OFFSET_CAL_TARGET) > AS8578_OFFSET_CAL_THRESHOLD) {
        err = AS8578_ERR_OFFSET_CAL;
    }
    AS8578_LOG_INFO("SEN%u: offset calibration offI %u offQ %u, I %u Q %u, STATUS 0x%04X: %s", ch, *offset_i, *offset_q,
                    sample->i, sample->q, sample->status, as8578_err_str(err));
    return err;
}

/* ---- Offset adjustment (AOC part 2) ---- */

typedef struct {
    bool low;
    bool high;
    uint32_t consecutive; /* conversions in a row outside the window */
} adjust_axis_t;

static void adjust_check(adjust_axis_t *axis, uint16_t value)
{
    axis->low = axis->low || value < AS8578_OFFSET_ADJ_LOW;
    axis->high = axis->high || value > AS8578_OFFSET_ADJ_HIGH;
}

/* Returns false when the offset cannot move (DAC limit, or one reading too low and another too high). */
static bool adjust_offset(adjust_axis_t *axis, uint8_t *offset)
{
    bool out = axis->low || axis->high;
    axis->consecutive = out ? axis->consecutive + 1u : 0u;
    if (axis->low && axis->high) {
        return false;
    }
    if (axis->consecutive < AS8578_OFFSET_ADJ_CONSECUTIVE) {
        return true;
    }
    if (axis->high) {
        if (*offset == AS8578_OFFSET_MAX) {
            return false;
        }
        (*offset)++;
    } else if (axis->low) {
        if (*offset == 0u) {
            return false;
        }
        (*offset)--;
    }
    return true;
}

static as8578_err_t measure_channels(const uint8_t *ch, as8578_sample_t *const *sample, uint8_t count,
                                     uint8_t *offset_i, uint8_t *offset_q)
{
    if (offset_i == NULL || offset_q == NULL) {
        return AS8578_ERR_ARG;
    }
    adjust_axis_t axis_i = {false, false, 0};
    adjust_axis_t axis_q = {false, false, 0};

    for (uint32_t attempt = 0; attempt < OFFSET_ADJ_MAX_ATTEMPTS; attempt++) {
        axis_i.low = axis_i.high = axis_q.low = axis_q.high = false;
        for (uint8_t n = 0; n < count; n++) {
            as8578_err_t err = as8578_convert(ch[n], *offset_i, *offset_q, sample[n]);
            if (err != AS8578_OK) {
                return err;
            }
            if (sample[n]->status & AS8578_STATUS_FATAL_MASK) {
                AS8578_LOG_ERR("SEN%u: STATUS 0x%04X, fatal flags 0x%04X", ch[n], sample[n]->status,
                               sample[n]->status & AS8578_STATUS_FATAL_MASK);
                return AS8578_ERR_STATUS;
            }
            adjust_check(&axis_i, sample[n]->i);
            adjust_check(&axis_q, sample[n]->q);
        }
        if (!axis_i.low && !axis_i.high && !axis_q.low && !axis_q.high) {
            return AS8578_OK;
        }
        uint8_t old_i = *offset_i;
        uint8_t old_q = *offset_q;
        if (!adjust_offset(&axis_i, offset_i) || !adjust_offset(&axis_q, offset_q)) {
            AS8578_LOG_ERR("SEN%u: offset stuck at offI %u offQ %u (I low %d high %d, Q low %d high %d)", ch[0],
                           *offset_i, *offset_q, axis_i.low, axis_i.high, axis_q.low, axis_q.high);
            return AS8578_ERR_OFFSET_ADJ;
        }
        if (*offset_i != old_i || *offset_q != old_q) {
            AS8578_LOG_INFO("SEN%u: offset adjusted offI %u -> %u, offQ %u -> %u", ch[0], old_i, *offset_i, old_q,
                            *offset_q);
        }
    }
    AS8578_LOG_ERR("SEN%u: offset adjustment not settled after %u attempts", ch[0], OFFSET_ADJ_MAX_ATTEMPTS);
    return AS8578_ERR_OFFSET_ADJ;
}

as8578_err_t as8578_measure(uint8_t ch, uint8_t *offset_i, uint8_t *offset_q, as8578_sample_t *sample)
{
    as8578_sample_t *samples[1] = {sample};
    return measure_channels(&ch, samples, 1u, offset_i, offset_q);
}

as8578_err_t as8578_measure_pair(uint8_t ch_a, uint8_t ch_b, uint8_t *offset_i, uint8_t *offset_q,
                                 as8578_sample_t *sample_a, as8578_sample_t *sample_b)
{
    const uint8_t ch[2] = {ch_a, ch_b};
    as8578_sample_t *samples[2] = {sample_a, sample_b};
    return measure_channels(ch, samples, 2u, offset_i, offset_q);
}

const char *as8578_err_str(as8578_err_t err)
{
    switch (err) {
    case AS8578_OK:
        return "ok";
    case AS8578_ERR_ARG:
        return "invalid argument";
    case AS8578_ERR_HAL:
        return "HAL error";
    case AS8578_ERR_EDIV:
        return "EDIV mismatch";
    case AS8578_ERR_ID:
        return "sensor ID mismatch";
    case AS8578_ERR_ADC_TIMEOUT:
        return "ADC timeout";
    case AS8578_ERR_STATUS:
        return "diagnostic flag set";
    case AS8578_ERR_OFFSET_CAL:
        return "offset calibration missed the target";
    case AS8578_ERR_OFFSET_ADJ:
        return "offset adjustment did not converge";
    }
    return "unknown";
}
