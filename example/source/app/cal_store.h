/**
 * @file  cal_store.h
 * @brief Per-channel calibration storage and scaling.
 *
 *  Three reference points per channel (all stored as signed DC-average counts):
 *    zero       — ADC dc_avg reading when input voltage = 0
 *    pos_rated  — ADC dc_avg reading when input = +Vrated  (→ +10000)
 *    neg_rated  — ADC dc_avg reading when input = -Vrated  (→ -10000)
 *
 *  Calibrated output formula:
 *    dc >= zero:  cal = (dc - zero) × 10000 / (pos_rated - zero),  range [0, +10000]
 *    dc <  zero:  cal = (dc - zero) × 10000 / (zero - neg_rated),  range [-10000, 0]
 *
 *  Calibration is triggered by Modbus writes via reg_map, which calls
 *  cal_save_*() with the current dc_avg read from acq_service.
 *  Direct parameter reads/writes allow a host to inspect or set stored values
 *  without physically applying a reference voltage.
 *
 *  Defaults: zero=0, pos_rated=32767, neg_rated=-32767
 *  (pass-through linear scaling until explicitly calibrated)
 */
#ifndef __CAL_STORE_H__
#define __CAL_STORE_H__

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CAL_CH_COUNT  (24U)

/* ------------------------------------------------------------------ */
/*  Life-cycle                                                          */
/* ------------------------------------------------------------------ */
void cal_store_init(void);

/* ------------------------------------------------------------------ */
/*  Apply calibration to a dc_avg sample → [-10000, +10000]           */
/* ------------------------------------------------------------------ */
int16_t cal_apply(uint8_t ch, int16_t dc_avg);

/* ------------------------------------------------------------------ */
/*  Trigger commands                                                    */
/*  Caller provides the current dc_avg value to save as a reference.  */
/* ------------------------------------------------------------------ */
bool cal_save_zero(uint8_t ch, int16_t dc_avg);
bool cal_save_pos_rated(uint8_t ch, int16_t dc_avg);
bool cal_save_neg_rated(uint8_t ch, int16_t dc_avg);

/* ------------------------------------------------------------------ */
/*  Read stored parameters (for Modbus FC03 readback)                  */
/* ------------------------------------------------------------------ */
int16_t cal_get_zero(uint8_t ch);
int16_t cal_get_pos_rated(uint8_t ch);
int16_t cal_get_neg_rated(uint8_t ch);

/* ------------------------------------------------------------------ */
/*  Write stored parameters directly (host can set without applying    */
/*  a physical reference voltage, e.g. factory-load a known table).   */
/* ------------------------------------------------------------------ */
bool cal_set_zero(uint8_t ch, int16_t val);
bool cal_set_pos_rated(uint8_t ch, int16_t val);
bool cal_set_neg_rated(uint8_t ch, int16_t val);

#ifdef __cplusplus
}
#endif

#endif /* __CAL_STORE_H__ */
