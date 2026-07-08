#include "param_store.h"

static params_t g_params;

void param_store_init(void)
{
    g_params.osr           = ADS131M08_OSR_64;
    g_params.power         = ADS131M08_POWER_HR2;
    g_params.target_frames = 1024U;
    g_params.ch_voltage    = 0U;
    g_params.ch_current    = 1U;
}

const params_t *param_store_get(void)
{
    return &g_params;
}

bool param_store_set_osr(uint16_t osr_index)
{
    if (osr_index > (uint16_t)ADS131M08_OSR_16384) {
        return false;
    }
    g_params.osr = (ads131m08_osr_t)osr_index;
    return true;
}

bool param_store_set_power(uint16_t power_index)
{
    if (power_index > (uint16_t)ADS131M08_POWER_HR2) {
        return false;
    }
    g_params.power = (ads131m08_power_t)power_index;
    return true;
}

bool param_store_set_frames(uint16_t frames)
{
    if ((frames == 0U) || (frames > 1024U)) {
        return false;
    }
    g_params.target_frames = frames;
    return true;
}

bool param_store_set_ch_voltage(uint16_t ch)
{
    if (ch > PARAM_CH_MAX) {
        return false;
    }
    g_params.ch_voltage = (uint8_t)ch;
    return true;
}

bool param_store_set_ch_current(uint16_t ch)
{
    if (ch > PARAM_CH_MAX) {
        return false;
    }
    g_params.ch_current = (uint8_t)ch;
    return true;
}
