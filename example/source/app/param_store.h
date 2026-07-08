/**
 * @file  param_store.h
 * @brief In-RAM parameter storage with range validation.
 */
#ifndef __PARAM_STORE_H__
#define __PARAM_STORE_H__

#include "ads131m08.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PARAM_CH_MAX  (23U)   /* valid channel indices: 0..23 */

typedef struct {
    ads131m08_osr_t   osr;           /* ADC over-sampling ratio      */
    ads131m08_power_t power;         /* ADC power mode               */
    uint32_t          target_frames; /* Acquisition frame count       */
    uint8_t           ch_voltage;    /* Voltage channel for power (0..23) */
    uint8_t           ch_current;    /* Current channel for power (0..23) */
} params_t;

void            param_store_init(void);
const params_t *param_store_get(void);

bool param_store_set_osr(uint16_t osr_index);
bool param_store_set_power(uint16_t power_index);
bool param_store_set_frames(uint16_t frames);
bool param_store_set_ch_voltage(uint16_t ch);
bool param_store_set_ch_current(uint16_t ch);

#ifdef __cplusplus
}
#endif

#endif /* __PARAM_STORE_H__ */
