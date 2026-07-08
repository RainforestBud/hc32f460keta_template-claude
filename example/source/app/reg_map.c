/**
 * @file  reg_map.c
 * @brief Modbus register dispatch — pure pull model.
 *
 *  Reads: fetch live data from acq_service / cal_store / param_store.
 *  Writes: route cal trigger commands and config updates to named functions.
 *
 *  Calibration trigger dispatch (one line per command type):
 *    FC06 write 0x0200 → cal_save_zero    ALL channels
 *    FC06 write 0x0201 → cal_save_pos_rated ALL channels
 *    FC06 write 0x0202 → cal_save_neg_rated ALL channels
 *    FC06 write 0x0210+N → cal_save_zero    channel N
 *    FC06 write 0x0228+N → cal_save_pos_rated channel N
 *    FC06 write 0x0240+N → cal_save_neg_rated channel N
 */
#include "reg_map.h"
#include "acq_service.h"
#include "cal_store.h"
#include "param_store.h"

void reg_map_init(void)
{
    /* Pull model — no shadow storage to initialise. */
}

/* ------------------------------------------------------------------ */
/*  Read                                                                */
/* ------------------------------------------------------------------ */
bool reg_map_read(uint16_t addr, uint16_t *val)
{
    uint8_t ch;

    if (val == NULL) { return false; }

    /* RMS: 0x0000–0x0017 */
    if (addr < REGMAP_RMS_BASE + REGMAP_RMS_COUNT) {
        *val = acq_service_get_rms((uint8_t)(addr - REGMAP_RMS_BASE));
        return true;
    }

    /* Peak-to-peak: 0x0018–0x002F */
    if ((addr >= REGMAP_PP_BASE) && (addr < REGMAP_PP_BASE + REGMAP_PP_COUNT)) {
        *val = acq_service_get_peak_peak((uint8_t)(addr - REGMAP_PP_BASE));
        return true;
    }

    /* DC average: 0x0030–0x0047 (int16 returned as raw uint16 bits) */
    if ((addr >= REGMAP_DC_BASE) && (addr < REGMAP_DC_BASE + REGMAP_DC_COUNT)) {
        *val = (uint16_t)acq_service_get_dc_avg((uint8_t)(addr - REGMAP_DC_BASE));
        return true;
    }

    /* Frequency × 100 (0.01 Hz): 0x0048–0x005F */
    if ((addr >= REGMAP_FREQ_BASE) && (addr < REGMAP_FREQ_BASE + REGMAP_FREQ_COUNT)) {
        *val = acq_service_get_freq_x100((uint8_t)(addr - REGMAP_FREQ_BASE));
        return true;
    }

    /* Calibrated value: 0x0060–0x0077 (int16 as uint16) */
    if ((addr >= REGMAP_CALVAL_BASE) && (addr < REGMAP_CALVAL_BASE + REGMAP_CALVAL_COUNT)) {
        *val = (uint16_t)acq_service_get_cal_val((uint8_t)(addr - REGMAP_CALVAL_BASE));
        return true;
    }

    /* Calibration parameters readback: 0x0300–0x0347 */
    if ((addr >= REGMAP_CALP_ZERO_BASE) && (addr < REGMAP_CALP_ZERO_BASE + REGMAP_CALP_COUNT)) {
        *val = (uint16_t)cal_get_zero((uint8_t)(addr - REGMAP_CALP_ZERO_BASE));
        return true;
    }
    if ((addr >= REGMAP_CALP_POS_BASE) && (addr < REGMAP_CALP_POS_BASE + REGMAP_CALP_COUNT)) {
        *val = (uint16_t)cal_get_pos_rated((uint8_t)(addr - REGMAP_CALP_POS_BASE));
        return true;
    }
    if ((addr >= REGMAP_CALP_NEG_BASE) && (addr < REGMAP_CALP_NEG_BASE + REGMAP_CALP_COUNT)) {
        *val = (uint16_t)cal_get_neg_rated((uint8_t)(addr - REGMAP_CALP_NEG_BASE));
        return true;
    }

    /* Acquisition config */
    switch (addr) {
    case REGMAP_OSR_REG:    *val = (uint16_t)param_store_get()->osr;           return true;
    case REGMAP_POWER_REG:  *val = (uint16_t)param_store_get()->power;         return true;
    case REGMAP_FRAMES_REG: *val = (uint16_t)param_store_get()->target_frames; return true;
    case REGMAP_CH_V_REG:   *val = (uint16_t)param_store_get()->ch_voltage;    return true;
    case REGMAP_CH_I_REG:   *val = (uint16_t)param_store_get()->ch_current;    return true;
    default: return false;
    }
}

/* ------------------------------------------------------------------ */
/*  Write                                                               */
/* ------------------------------------------------------------------ */
bool reg_map_write(uint16_t addr, uint16_t val)
{
    uint8_t ch;

    /* ---- Acquisition config ---- */
    switch (addr) {
    case REGMAP_OSR_REG:    return param_store_set_osr(val);
    case REGMAP_POWER_REG:  return param_store_set_power(val);
    case REGMAP_FRAMES_REG: return param_store_set_frames(val);
    case REGMAP_CH_V_REG:   return param_store_set_ch_voltage(val);
    case REGMAP_CH_I_REG:   return param_store_set_ch_current(val);
    default: break;
    }

    /* ---- Calibration trigger — save ALL channels at once ---- */
    if (addr == REGMAP_CAL_ZERO_ALL) {
        for (ch = 0U; ch < REGMAP_CAL_CH_COUNT; ch++) {
            cal_save_zero(ch, acq_service_get_dc_avg(ch));
        }
        return true;
    }
    if (addr == REGMAP_CAL_POS_ALL) {
        for (ch = 0U; ch < REGMAP_CAL_CH_COUNT; ch++) {
            cal_save_pos_rated(ch, acq_service_get_dc_avg(ch));
        }
        return true;
    }
    if (addr == REGMAP_CAL_NEG_ALL) {
        for (ch = 0U; ch < REGMAP_CAL_CH_COUNT; ch++) {
            cal_save_neg_rated(ch, acq_service_get_dc_avg(ch));
        }
        return true;
    }

    /* ---- Calibration trigger — per channel ---- */
    if ((addr >= REGMAP_CAL_ZERO_BASE) && (addr < REGMAP_CAL_ZERO_BASE + REGMAP_CAL_CH_COUNT)) {
        ch = (uint8_t)(addr - REGMAP_CAL_ZERO_BASE);
        return cal_save_zero(ch, acq_service_get_dc_avg(ch));
    }
    if ((addr >= REGMAP_CAL_POS_BASE) && (addr < REGMAP_CAL_POS_BASE + REGMAP_CAL_CH_COUNT)) {
        ch = (uint8_t)(addr - REGMAP_CAL_POS_BASE);
        return cal_save_pos_rated(ch, acq_service_get_dc_avg(ch));
    }
    if ((addr >= REGMAP_CAL_NEG_BASE) && (addr < REGMAP_CAL_NEG_BASE + REGMAP_CAL_CH_COUNT)) {
        ch = (uint8_t)(addr - REGMAP_CAL_NEG_BASE);
        return cal_save_neg_rated(ch, acq_service_get_dc_avg(ch));
    }

    /* ---- Calibration parameters direct write ---- */
    if ((addr >= REGMAP_CALP_ZERO_BASE) && (addr < REGMAP_CALP_ZERO_BASE + REGMAP_CALP_COUNT)) {
        return cal_set_zero((uint8_t)(addr - REGMAP_CALP_ZERO_BASE), (int16_t)val);
    }
    if ((addr >= REGMAP_CALP_POS_BASE) && (addr < REGMAP_CALP_POS_BASE + REGMAP_CALP_COUNT)) {
        return cal_set_pos_rated((uint8_t)(addr - REGMAP_CALP_POS_BASE), (int16_t)val);
    }
    if ((addr >= REGMAP_CALP_NEG_BASE) && (addr < REGMAP_CALP_NEG_BASE + REGMAP_CALP_COUNT)) {
        return cal_set_neg_rated((uint8_t)(addr - REGMAP_CALP_NEG_BASE), (int16_t)val);
    }

    return false;
}

/* ------------------------------------------------------------------ */
/*  Block write (FC16)                                                  */
/* ------------------------------------------------------------------ */
bool reg_map_write_block(uint16_t start, const uint16_t *vals, uint16_t count)
{
    uint16_t i;

    if (vals == NULL) { return false; }
    for (i = 0U; i < count; i++) {
        if (!reg_map_write((uint16_t)(start + i), vals[i])) {
            return false;
        }
    }
    return true;
}
