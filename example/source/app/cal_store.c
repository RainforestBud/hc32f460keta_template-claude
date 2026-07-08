#include "cal_store.h"

typedef struct {
    int16_t zero;
    int16_t pos_rated;
    int16_t neg_rated;
} cal_entry_t;

static cal_entry_t g_cal[CAL_CH_COUNT];

void cal_store_init(void)
{
    uint8_t i;
    for (i = 0U; i < CAL_CH_COUNT; i++) {
        g_cal[i].zero      =      0;
        g_cal[i].pos_rated =  32767;
        g_cal[i].neg_rated = -32767;
    }
}

int16_t cal_apply(uint8_t ch, int16_t dc_avg)
{
    int32_t num, den, result;

    if (ch >= CAL_CH_COUNT) { return 0; }

    num = (int32_t)dc_avg - (int32_t)g_cal[ch].zero;

    if (num >= 0) {
        den = (int32_t)g_cal[ch].pos_rated - (int32_t)g_cal[ch].zero;
        if (den <= 0) { return 0; }
        result = num * 10000L / den;
        return (result > 10000L) ? (int16_t)10000 : (int16_t)result;
    } else {
        den = (int32_t)g_cal[ch].zero - (int32_t)g_cal[ch].neg_rated;
        if (den <= 0) { return 0; }
        result = num * 10000L / den;
        return (result < -10000L) ? (int16_t)-10000 : (int16_t)result;
    }
}

bool cal_save_zero(uint8_t ch, int16_t dc_avg)
{
    if (ch >= CAL_CH_COUNT) { return false; }
    g_cal[ch].zero = dc_avg;
    return true;
}

bool cal_save_pos_rated(uint8_t ch, int16_t dc_avg)
{
    if (ch >= CAL_CH_COUNT) { return false; }
    g_cal[ch].pos_rated = dc_avg;
    return true;
}

bool cal_save_neg_rated(uint8_t ch, int16_t dc_avg)
{
    if (ch >= CAL_CH_COUNT) { return false; }
    g_cal[ch].neg_rated = dc_avg;
    return true;
}

int16_t cal_get_zero(uint8_t ch)
{
    return (ch < CAL_CH_COUNT) ? g_cal[ch].zero : 0;
}

int16_t cal_get_pos_rated(uint8_t ch)
{
    return (ch < CAL_CH_COUNT) ? g_cal[ch].pos_rated : 0;
}

int16_t cal_get_neg_rated(uint8_t ch)
{
    return (ch < CAL_CH_COUNT) ? g_cal[ch].neg_rated : 0;
}

bool cal_set_zero(uint8_t ch, int16_t val)
{
    if (ch >= CAL_CH_COUNT) { return false; }
    g_cal[ch].zero = val;
    return true;
}

bool cal_set_pos_rated(uint8_t ch, int16_t val)
{
    if (ch >= CAL_CH_COUNT) { return false; }
    g_cal[ch].pos_rated = val;
    return true;
}

bool cal_set_neg_rated(uint8_t ch, int16_t val)
{
    if (ch >= CAL_CH_COUNT) { return false; }
    g_cal[ch].neg_rated = val;
    return true;
}
