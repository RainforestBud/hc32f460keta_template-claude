#include "acq_service.h"
#include "ads131m08.h"
#include "ads131m08_capture.h"
#include "cal_store.h"
#include "param_store.h"
#include "platform_uart.h"
#include <string.h>
#include <stdio.h>

/* ------------------------------------------------------------------ */
/*  Configuration                                                       */
/* ------------------------------------------------------------------ */
#define TOTAL_CH   (24U)

/* Sample rate = fmod / OSR.
 * fmod = MCLK / 8 = 4 MHz / 8 = 500 kHz (ADS131M08 CLKIN_DIV default). */
#define ACQ_FMOD_HZ  (500000UL)

static const uint32_t k_osr_val[10U] = {
    32U, 64U, 128U, 256U, 512U, 1024U, 2048U, 4096U, 8192U, 16384U
};

/* ------------------------------------------------------------------ */
/*  Measurement arrays                                                  */
/* ------------------------------------------------------------------ */
static uint16_t g_rms[TOTAL_CH];
static uint16_t g_peak_peak[TOTAL_CH];
static int16_t  g_dc_avg[TOTAL_CH];
static uint16_t g_freq_x100[TOTAL_CH];
static int16_t  g_cal_val[TOTAL_CH];   /* calibrated dc_avg → −10000..+10000 */

static power_result_t g_power;

/* ------------------------------------------------------------------ */
/*  State machine                                                       */
/* ------------------------------------------------------------------ */
static acq_state_t g_state        = ACQ_IDLE;
static uint8_t     g_proc_channel = 0U;

/* ------------------------------------------------------------------ */
/*  arccos look-up table                                                */
/*  21 entries from PF = −1.0 to +1.0 in steps of 0.1                 */
/*  Values in tenths-of-degrees (1800 = 180°, 0 = 0°)                 */
/* ------------------------------------------------------------------ */
static const uint16_t k_acos_lut[21U] = {
    1800U, 1542U, 1431U, 1344U, 1269U, 1200U,   /* −1.0 … −0.5 */
    1136U, 1075U, 1015U,  957U,  900U,           /* −0.4 … 0.0  */
     843U,  785U,  725U,  664U,  600U,           /*  0.1 … 0.5  */
     531U,  456U,  369U,  258U,    0U            /*  0.6 … 1.0  */
};

static int16_t acos_lut(int32_t pf_x10000)
{
    int32_t shifted, idx, frac, a, b;

    if (pf_x10000 >= 10000) { return 0; }
    if (pf_x10000 <= -10000) { return 1800; }

    shifted = pf_x10000 + 10000;
    idx     = shifted / 1000;
    frac    = shifted % 1000;
    if (idx >= 20) { return 0; }

    a = (int32_t)k_acos_lut[idx];
    b = (int32_t)k_acos_lut[idx + 1U];
    return (int16_t)(a + (b - a) * frac / 1000);
}

/* ------------------------------------------------------------------ */
/*  Integer square root (no FPU)                                        */
/* ------------------------------------------------------------------ */
static uint32_t isqrt32(uint64_t n)
{
    uint64_t x = n;
    uint64_t y = 0U;
    uint64_t b = (uint64_t)1U << 62U;

    while (b > x) { b >>= 2U; }
    while (b != 0U) {
        if (x >= (y | b)) {
            x -= (y | b);
            y = (y >> 1U) | b;
        } else {
            y >>= 1U;
        }
        b >>= 2U;
    }
    return (uint32_t)y;
}

/* ------------------------------------------------------------------ */
/*  Output data rate from configured OSR                               */
/* ------------------------------------------------------------------ */
static uint32_t get_odr_hz(void)
{
    uint8_t idx = (uint8_t)param_store_get()->osr;
    if (idx >= 10U) { idx = 1U; }
    return ACQ_FMOD_HZ / k_osr_val[idx];
}

/* ------------------------------------------------------------------ */
/*  Per-channel metrics (two passes through the DMA buffer)            */
/* ------------------------------------------------------------------ */
static void compute_channel_metrics(uint8_t ch)
{
    uint8_t          adc_idx = ch / ADS131M08_CHANNELS;
    uint8_t          ch_idx  = ch % ADS131M08_CHANNELS;
    uint32_t         frames  = capture_frame_count();
    const uint16_t  *raw;
    int32_t          s;
    int64_t          sum    = 0;
    int64_t          sum_sq = 0;
    int32_t          mn     =  32767;
    int32_t          mx     = -32768;
    uint32_t         crossings = 0U;
    int32_t          prev   = 0;
    bool             first  = true;
    uint32_t         f;

    if (frames == 0U) {
        g_rms[ch] = g_peak_peak[ch] = g_freq_x100[ch] = 0U;
        g_dc_avg[ch] = g_cal_val[ch] = 0;
        return;
    }

    /* Pass 1: mean, RMS accumulator, min, max */
    for (f = 0U; f < frames; f++) {
        raw = capture_raw_frame(f, adc_idx);
        if (raw == NULL) { continue; }
        s       = (int32_t)(int16_t)raw[1U + ch_idx];
        sum    += s;
        sum_sq += (int64_t)s * s;
        if (s > mx) { mx = s; }
        if (s < mn) { mn = s; }
    }

    int32_t dc = (int32_t)(sum / (int64_t)frames);

    /* Pass 2: upward zero-crossings relative to DC (AC frequency) */
    for (f = 0U; f < frames; f++) {
        raw = capture_raw_frame(f, adc_idx);
        if (raw == NULL) { continue; }
        s = (int32_t)(int16_t)raw[1U + ch_idx] - dc;
        if (!first && (prev < 0) && (s >= 0)) { crossings++; }
        prev  = s;
        first = false;
    }

    /* Frequency: f = crossings × Fs / (2 × N), in units of 0.01 Hz */
    uint32_t fs       = get_odr_hz();
    uint64_t freq_num = (uint64_t)crossings * (uint64_t)fs * 100UL;
    uint64_t freq_den = 2UL * (uint64_t)frames;
    uint32_t freq_val = (freq_den > 0U) ? (uint32_t)(freq_num / freq_den) : 0U;

    g_rms[ch]       = (uint16_t)isqrt32((uint64_t)(sum_sq / (int64_t)frames));
    g_peak_peak[ch] = (mx >= mn) ? (uint16_t)((uint32_t)(mx - mn)) : 0U;
    g_dc_avg[ch]    = (int16_t)dc;
    g_freq_x100[ch] = (freq_val > 65535U) ? 65535U : (uint16_t)freq_val;
    g_cal_val[ch]   = cal_apply(ch, (int16_t)dc);
}

/* ------------------------------------------------------------------ */
/*  Power analysis                                                      */
/* ------------------------------------------------------------------ */
static void compute_power(void)
{
    const params_t  *p      = param_store_get();
    uint8_t          ch_v   = p->ch_voltage;
    uint8_t          ch_i   = p->ch_current;
    uint8_t          adc_v  = ch_v / ADS131M08_CHANNELS;
    uint8_t          ci_v   = ch_v % ADS131M08_CHANNELS;
    uint8_t          adc_i  = ch_i / ADS131M08_CHANNELS;
    uint8_t          ci_i   = ch_i % ADS131M08_CHANNELS;
    uint32_t         frames = capture_frame_count();
    const uint16_t  *rv, *ri;
    int64_t          sum_vi = 0;
    uint32_t         f;

    for (f = 0U; f < frames; f++) {
        rv = capture_raw_frame(f, adc_v);
        ri = capture_raw_frame(f, adc_i);
        if ((rv == NULL) || (ri == NULL)) { continue; }
        sum_vi += (int64_t)(int32_t)(int16_t)rv[1U + ci_v]
                * (int64_t)(int32_t)(int16_t)ri[1U + ci_i];
    }

    int32_t  P    = (frames > 0U) ? (int32_t)(sum_vi / (int64_t)frames) : 0;
    uint32_t Vrms = (uint32_t)g_rms[ch_v];
    uint32_t Irms = (uint32_t)g_rms[ch_i];
    uint32_t S    = Vrms * Irms;

    int64_t  Q_sq = (int64_t)S * (int64_t)S - (int64_t)P * (int64_t)P;
    uint32_t Q    = (Q_sq > 0) ? isqrt32((uint64_t)Q_sq) : 0U;

    int32_t  PF = (S > 0U) ? (int32_t)((int64_t)P * 10000L / (int64_t)S) : 0;
    if (PF >  10000) { PF =  10000; }
    if (PF < -10000) { PF = -10000; }

    g_power.P           = P;
    g_power.Q           = (int32_t)Q;
    g_power.S           = S;
    g_power.PF_x10000   = (int16_t)PF;
    g_power.theta_deg10 = acos_lut(PF);
    g_power.ch_v        = ch_v;
    g_power.ch_i        = ch_i;
    g_power.valid       = true;
}

/* ------------------------------------------------------------------ */
/*  UART debug print of power result (static buf, DMA-safe)           */
/* ------------------------------------------------------------------ */
static void power_debug_print(void)
{
    static char buf[160];
    int32_t pf_int  =  g_power.PF_x10000 / 100;
    int32_t pf_frac = (g_power.PF_x10000 < 0 ? -g_power.PF_x10000
                                               :  g_power.PF_x10000) % 100;
    int16_t th      =  g_power.theta_deg10;
    int     th_int  = (int)(th / 10);
    int     th_frac = (int)((th < 0 ? -th : th) % 10);
    int     len;

    len = sprintf(buf,
        "\r\nPWR V=ch%u I=ch%u P=%ld S=%lu Q=%ld PF=%ld.%02ld ANG=%d.%ddeg\r\n",
        (unsigned)g_power.ch_v,
        (unsigned)g_power.ch_i,
        (long)g_power.P,
        (unsigned long)g_power.S,
        (long)g_power.Q,
        (long)pf_int, (long)pf_frac,
        th_int, th_frac);

    if ((len > 0) && !platform_uart_tx_busy()) {
        platform_uart_transmit((const uint8_t *)buf, (uint16_t)len);
    }
}

/* ------------------------------------------------------------------ */
/*  Public API                                                          */
/* ------------------------------------------------------------------ */

void acq_service_init(void)
{
    ads131m08_t *devs[3U];
    extern ads131m08_t g_adc[3U];

    devs[0U] = &g_adc[0U];
    devs[1U] = &g_adc[1U];
    devs[2U] = &g_adc[2U];
    capture_init(devs);

    (void)memset(g_rms,       0, sizeof(g_rms));
    (void)memset(g_peak_peak, 0, sizeof(g_peak_peak));
    (void)memset(g_dc_avg,    0, sizeof(g_dc_avg));
    (void)memset(g_freq_x100, 0, sizeof(g_freq_x100));
    (void)memset(g_cal_val,   0, sizeof(g_cal_val));
    (void)memset(&g_power,    0, sizeof(g_power));

    g_state = ACQ_IDLE;
}

void acq_service_start(void)
{
    if (g_state != ACQ_IDLE) { return; }
    g_proc_channel = 0U;
    g_state        = ACQ_CAPTURING;
    capture_start(param_store_get()->target_frames);
}

void acq_service_run(void)
{
    switch (g_state) {

    case ACQ_IDLE:
        acq_service_start();
        break;

    case ACQ_CAPTURING:
        if (capture_is_done()) {
            g_state        = ACQ_PROCESSING;
            g_proc_channel = 0U;
        }
        break;

    case ACQ_PROCESSING:
        if (g_proc_channel < TOTAL_CH) {
            compute_channel_metrics(g_proc_channel);
            g_proc_channel++;
        } else {
            g_state = ACQ_POWER_CALC;
        }
        break;

    case ACQ_POWER_CALC:
        compute_power();
        power_debug_print();
        g_state = ACQ_READY;
        break;

    case ACQ_READY:
        capture_stop();
        g_state = ACQ_IDLE;
        break;
    }
}

acq_state_t acq_service_state(void) { return g_state; }

uint16_t acq_service_get_rms(uint8_t ch)
{
    return (ch < TOTAL_CH) ? g_rms[ch] : 0U;
}

uint16_t acq_service_get_peak_peak(uint8_t ch)
{
    return (ch < TOTAL_CH) ? g_peak_peak[ch] : 0U;
}

int16_t acq_service_get_dc_avg(uint8_t ch)
{
    return (ch < TOTAL_CH) ? g_dc_avg[ch] : 0;
}

uint16_t acq_service_get_freq_x100(uint8_t ch)
{
    return (ch < TOTAL_CH) ? g_freq_x100[ch] : 0U;
}

int16_t acq_service_get_cal_val(uint8_t ch)
{
    return (ch < TOTAL_CH) ? g_cal_val[ch] : 0;
}

const power_result_t *acq_service_get_power(void)
{
    return &g_power;
}
