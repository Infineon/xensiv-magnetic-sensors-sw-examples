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

#include "as8578_app_print.h"

#include <stdio.h>

#include "as8578_config.h"
#include "as8578_log.h"

#define RP_OPEN_KOHM 1000.0f /* Rp above this is printed as open */
#define RAD_TO_DEG_F 57.2957795f

static const char *const k_board_load[AS8578_NUM_CHANNELS] = AS8578_BOARD_LOADS;

static const char *const k_status_names[] = {
    "CBF", "NCLK", "PGA2F", "PGA1F", "TX2F", "TX1F", "TEST", "OCSEN", "OCSLD", "REGF", "BPFF", "PPSF", "OTPF",
};

/* Meaning of the AFE register codes. */
static const char *const k_txv_text[4] = {"0 V", "0.5 Vpp", "1.0 Vpp", "0 V"};
static const char *const k_cbg_text[4] = {"18 kOhm", "9 kOhm", "4.5 kOhm", "2.25 kOhm"};
static const char *const k_pga_text[8] = {"x36", "x24", "x16", "x10.67", "x7.11", "x4.74", "x3.16", "x2.11"};
static const char *const k_sdg_text[4] = {"x1.00", "x0.95", "x0.90", "x0.85"};
static const char *const k_dclk_text[4] = {"I/Q in phase", "Q/I in phase", "I/Q 180 deg", "Q/I 180 deg"};
static const char *const k_ts_text[4] = {"400 us", "576 us", "664 us", "400 us"};
static const char *const k_accu_text[4] = {"4", "8", "16", "4"};
static const char *const k_adc_cs_text[4] = {"250 kHz", "500 kHz", "1000 kHz", "250 kHz"};

/* Diagnostic flags STATUS[12:0]; the EDIV echo in [15:13] is left out. */
static unsigned status_flags(uint16_t status)
{
    return status & AS8578_STATUS_FLAGS_MASK;
}

static void print_flag_names(uint16_t status)
{
    for (unsigned bit = 0; bit < sizeof(k_status_names) / sizeof(k_status_names[0]); bit++) {
        if (status & (1u << bit)) {
            as8578_printf(" %s", k_status_names[bit]);
        }
    }
}

/* ---- Configuration ---- */

static void print_setting(const char *name, unsigned code, const char *value, const char *what)
{
    as8578_printf("  %-10s%3u  %-13s%s\n", name, code, value, what);
}

void as8578_app_print_config(void)
{
    const as8578_afe_t *afe = as8578_app_afe();
    static const uint8_t meas[] = AS8578_MEAS_CHANNELS;
    char freq[16];

    as8578_printf("AS8578 sample code\n");
    as8578_printf("  CLK_E     %lu Hz, EDIV divide %lu -> MCLK 4 MHz\n", (unsigned long)AS8578_CLK_E_HZ,
                  (unsigned long)(AS8578_CLK_E_HZ / AS8578_MCLK_HZ));
    as8578_printf("  SPI       %lu Hz, mode 0, CS active high\n", (unsigned long)AS8578_SPI_HZ);
    (void)snprintf(freq, sizeof(freq), "%.2f kHz", (double)as8578_calc_freq_khz(afe->freq));
    print_setting("FREQ", afe->freq, freq, "sensor drive frequency");
    print_setting("TXV", afe->txv, k_txv_text[afe->txv & 0x3u], "sensor drive voltage");
    print_setting("CBG", afe->cbg, k_cbg_text[afe->cbg & 0x3u], "current buffer gain");
    print_setting("PGA", afe->pga, k_pga_text[afe->pga & 0x7u], "PGA gain");
    print_setting("SDG", afe->sdg, k_sdg_text[afe->sdg & 0x3u], "VAR_SEN gain");
    print_setting("DCLK", afe->dclk, k_dclk_text[afe->dclk & 0x3u], "demodulation clock");
    print_setting("ADC TS", afe->adc_ts, k_ts_text[afe->adc_ts & 0x3u], "settling time");
    print_setting("ADC ACCU", afe->adc_accu, k_accu_text[afe->adc_accu & 0x3u], "accumulated samples");
    print_setting("ADC CS", afe->adc_cs, k_adc_cs_text[afe->adc_cs & 0x3u], "ADC clock");
    print_setting("VAR_SEN", afe->var_sen, afe->var_sen ? "driven" : "open", "cable shield driver");
    as8578_printf("  REF_LO    SEN%u %.2f pF, REF_HI SEN%u %.2f pF\n", (unsigned)AS8578_REF_LO_CH,
                  (double)AS8578_REF_LO_PF, (unsigned)AS8578_REF_HI_CH, (double)AS8578_REF_HI_PF);
    as8578_printf("  Measured ");
    for (size_t n = 0; n < sizeof(meas); n++) {
        as8578_printf(" SEN%u", meas[n]);
    }
    as8578_printf("\n");
    as8578_printf("  offset cal  target %u +/- %u, seed offset %u\n", AS8578_OFFSET_CAL_TARGET,
                  AS8578_OFFSET_CAL_THRESHOLD, AS8578_OFFSET_CAL_SEED);
    as8578_printf("  offset adj  window %u..%u, step after %u conversions outside\n", AS8578_OFFSET_ADJ_LOW,
                  AS8578_OFFSET_ADJ_HIGH, AS8578_OFFSET_ADJ_CONSECUTIVE);
}

/* ---- Tables: role, channel, I, Q, offset I, offset Q, status, then table-specific columns ---- */

static void print_sample_header(void)
{
    as8578_printf("%-4s%-6s%6s%6s%6s%6s%8s", "", "ch", "I", "Q", "offI", "offQ", "status");
}

static void print_sample(const char *role, uint8_t ch, const as8578_sample_t *s)
{
    as8578_printf("%-4sSEN%-3u%6u%6u%6u%6u  0x%04X", role, ch, s->i, s->q, s->offset_i, s->offset_q,
                  status_flags(s->status));
}

static void print_calibration_row(const char *role, uint8_t ch, const as8578_sample_t *s, const char *result)
{
    print_sample(role, ch, s);
    as8578_printf("  %s", result);
    print_flag_names(s->status);
    as8578_printf("\n");
}

void as8578_app_print_init(as8578_err_t err, uint16_t status, const as8578_app_result_t *r)
{
    as8578_printf("init: %s", as8578_err_str(err));
    if (err != AS8578_OK) {
        as8578_printf(", status 0x%04X", status_flags(status));
        print_flag_names(status);
        as8578_printf("\n");
        return;
    }
    as8578_printf("\n");

    as8578_printf("--- offset calibration: target %u +/- %u, references share one offset pair ---\n",
                  AS8578_OFFSET_CAL_TARGET, AS8578_OFFSET_CAL_THRESHOLD);
    print_sample_header();
    as8578_printf("  result\n");
    print_calibration_row("LO", AS8578_REF_LO_CH, &r->ref_lo, "ok");
    print_calibration_row("HI", AS8578_REF_HI_CH, &r->ref_hi, "ok");
    for (uint8_t n = 0; n < r->count; n++) {
        const as8578_app_channel_t *c = &r->ch[n];
        print_calibration_row("", c->channel, &c->sample, as8578_err_str(c->err));
    }
}

static void print_row(const char *role, uint8_t ch, const as8578_sample_t *s, const char *cp, const char *rp,
                      const char *load, as8578_err_t err)
{
    print_sample(role, ch, s);
    as8578_printf("%10s%10s  ", cp, rp);
    if (status_flags(s->status) == 0u && err == AS8578_OK) {
        as8578_printf("%s\n", load);
        return;
    }
    as8578_printf("%-18s", load);
    print_flag_names(s->status);
    if (err != AS8578_OK) {
        as8578_printf(" error: %s", as8578_err_str(err));
    }
    as8578_printf("\n");
}

void as8578_app_print_measure(uint32_t count, as8578_err_t err, const as8578_app_result_t *r)
{
    if (err != AS8578_OK) {
        as8578_printf("reference channel error: %s, LO status 0x%04X", as8578_err_str(err),
                      status_flags(r->ref_lo.status));
        print_flag_names(r->ref_lo.status);
        as8578_printf(", HI status 0x%04X", status_flags(r->ref_hi.status));
        print_flag_names(r->ref_hi.status);
        as8578_printf("\n");
        return;
    }

    char cp[16];
    char rp[16];
    as8578_printf("--- measurement %lu ---\n", (unsigned long)count);
    print_sample_header();
    as8578_printf("%10s%10s  %-18sflags\n", "Cp[pF]", "Rp[kOhm]", "board load");
    (void)snprintf(cp, sizeof(cp), "%.2f", (double)AS8578_REF_LO_PF);
    print_row("LO", AS8578_REF_LO_CH, &r->ref_lo, cp, "-", k_board_load[AS8578_REF_LO_CH], AS8578_OK);
    (void)snprintf(cp, sizeof(cp), "%.2f", (double)AS8578_REF_HI_PF);
    print_row("HI", AS8578_REF_HI_CH, &r->ref_hi, cp, "-", k_board_load[AS8578_REF_HI_CH], AS8578_OK);

    for (uint8_t n = 0; n < r->count; n++) {
        const as8578_app_channel_t *c = &r->ch[n];
        (void)snprintf(cp, sizeof(cp), "-");
        (void)snprintf(rp, sizeof(rp), "-");
        if (c->err == AS8578_OK) {
            (void)snprintf(cp, sizeof(cp), "%.2f", (double)c->value.cp_pf);
            if (c->value.rp_valid && c->value.rp_kohm < RP_OPEN_KOHM) {
                (void)snprintf(rp, sizeof(rp), "%.2f", (double)c->value.rp_kohm);
            } else {
                (void)snprintf(rp, sizeof(rp), "open");
            }
        }
        print_row("", c->channel, &c->sample, cp, rp, k_board_load[c->channel], c->err);
    }
    as8578_printf("gamma %.2f deg, sensitivity %.3f LSB/pF (nominal %.3f LSB/pF)\n",
                  (double)(r->ref_cal.gamma_rad * RAD_TO_DEG_F), (double)r->ref_cal.sens_c, (double)r->sens_c_nominal);
}
