/**
 * @file  reg_map.h
 * @brief Modbus holding register address map.
 *
 *  ┌─────────────────────────────────────────────────────────────────┐
 *  │  ADDR          COUNT  ACCESS  DESCRIPTION                       │
 *  ├─────────────────────────────────────────────────────────────────┤
 *  │  0x0000–0x0017   24    RO    RMS               (ADC counts)     │
 *  │  0x0018–0x002F   24    RO    Peak-to-peak      (ADC counts)     │
 *  │  0x0030–0x0047   24    RO    DC average        (int16 as uint16)│
 *  │  0x0048–0x005F   24    RO    Frequency × 100   (0.01 Hz)        │
 *  │  0x0060–0x0077   24    RO    Calibrated value  (-10000..+10000) │
 *  ├─────────────────────────────────────────────────────────────────┤
 *  │  0x0100          1     RW    OSR index    (0=OSR32..9=OSR16384) │
 *  │  0x0101          1     RW    Power mode   (0=VLP..3=HR2)        │
 *  │  0x0102          1     RW    Frame count  (1..1024)             │
 *  │  0x0103          1     RW    Voltage ch   (0..23, power calc)   │
 *  │  0x0104          1     RW    Current ch   (0..23, power calc)   │
 *  ├─────────────────────────────────────────────────────────────────┤
 *  │  Calibration trigger commands (write any value to execute):      │
 *  │  0x0200          1     WO    Save zero ALL channels              │
 *  │  0x0201          1     WO    Save pos-rated ALL channels         │
 *  │  0x0202          1     WO    Save neg-rated ALL channels         │
 *  │  0x0210–0x0227   24    WO    Save zero      channel N           │
 *  │  0x0228–0x023F   24    WO    Save pos-rated channel N           │
 *  │  0x0240–0x0257   24    WO    Save neg-rated channel N           │
 *  ├─────────────────────────────────────────────────────────────────┤
 *  │  Calibration parameters (readable and writable directly):        │
 *  │  0x0300–0x0317   24    RW    Zero     ref[ch] (int16 as uint16) │
 *  │  0x0318–0x032F   24    RW    Pos-rated ref[ch]                  │
 *  │  0x0330–0x0347   24    RW    Neg-rated ref[ch]                  │
 *  └─────────────────────────────────────────────────────────────────┘
 */
#ifndef __REG_MAP_H__
#define __REG_MAP_H__

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Read-only measurement results ---- */
#define REGMAP_RMS_BASE       (0x0000U)
#define REGMAP_RMS_COUNT      (24U)
#define REGMAP_PP_BASE        (0x0018U)
#define REGMAP_PP_COUNT       (24U)
#define REGMAP_DC_BASE        (0x0030U)
#define REGMAP_DC_COUNT       (24U)
#define REGMAP_FREQ_BASE      (0x0048U)
#define REGMAP_FREQ_COUNT     (24U)
#define REGMAP_CALVAL_BASE    (0x0060U)   /* calibrated, −10000..+10000 */
#define REGMAP_CALVAL_COUNT   (24U)

/* ---- Read-write acquisition config ---- */
#define REGMAP_OSR_REG        (0x0100U)
#define REGMAP_POWER_REG      (0x0101U)
#define REGMAP_FRAMES_REG     (0x0102U)
#define REGMAP_CH_V_REG       (0x0103U)
#define REGMAP_CH_I_REG       (0x0104U)

/* ---- Calibration trigger commands (write-only, any value) ---- */
#define REGMAP_CAL_ZERO_ALL   (0x0200U)   /* save zero    for ALL 24 ch */
#define REGMAP_CAL_POS_ALL    (0x0201U)   /* save +rated  for ALL 24 ch */
#define REGMAP_CAL_NEG_ALL    (0x0202U)   /* save −rated  for ALL 24 ch */
#define REGMAP_CAL_ZERO_BASE  (0x0210U)   /* + ch: save zero    ch N    */
#define REGMAP_CAL_POS_BASE   (0x0228U)   /* + ch: save +rated  ch N    */
#define REGMAP_CAL_NEG_BASE   (0x0240U)   /* + ch: save −rated  ch N    */
#define REGMAP_CAL_CH_COUNT   (24U)

/* ---- Calibration parameters (RW, int16 stored as uint16) ---- */
#define REGMAP_CALP_ZERO_BASE (0x0300U)
#define REGMAP_CALP_POS_BASE  (0x0318U)
#define REGMAP_CALP_NEG_BASE  (0x0330U)
#define REGMAP_CALP_COUNT     (24U)

/* ------------------------------------------------------------------ */
void reg_map_init(void);
bool reg_map_read(uint16_t addr, uint16_t *val);
bool reg_map_write(uint16_t addr, uint16_t val);
bool reg_map_write_block(uint16_t start, const uint16_t *vals, uint16_t count);

#ifdef __cplusplus
}
#endif

#endif /* __REG_MAP_H__ */
