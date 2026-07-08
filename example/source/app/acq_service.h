/**
 * @file  acq_service.h
 * @brief ADC acquisition state machine + DSP metrics.
 *
 *  State machine: IDLE → CAPTURING → PROCESSING → POWER_CALC → READY → IDLE
 *
 *  Per-channel metrics (updated each acquisition cycle, pulled by reg_map):
 *    RMS, peak-to-peak, DC average, frequency (0.01 Hz), calibrated value
 *
 *  Power analysis (UART debug output, no Modbus address):
 *    Active P, reactive Q, apparent S, power factor, phase angle.
 *    Channels selected via param_store ch_voltage / ch_current.
 */
#ifndef __ACQ_SERVICE_H__
#define __ACQ_SERVICE_H__

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  State machine                                                       */
/* ------------------------------------------------------------------ */
typedef enum {
    ACQ_IDLE        = 0,
    ACQ_CAPTURING   = 1,
    ACQ_PROCESSING  = 2,
    ACQ_POWER_CALC  = 3,
    ACQ_READY       = 4,
} acq_state_t;

/* ------------------------------------------------------------------ */
/*  Power analysis result  (UART debug only, not in Modbus map)        */
/* ------------------------------------------------------------------ */
typedef struct {
    int32_t  P;             /* Active power   (ADC-count² units)     */
    int32_t  Q;             /* Reactive power                        */
    uint32_t S;             /* Apparent power = Vrms × Irms          */
    int16_t  PF_x10000;     /* Power factor × 10000 (−10000..10000) */
    int16_t  theta_deg10;   /* Phase angle in 0.1° units (0..1800)  */
    uint8_t  ch_v;
    uint8_t  ch_i;
    bool     valid;
} power_result_t;

/* ------------------------------------------------------------------ */
/*  Life-cycle                                                          */
/* ------------------------------------------------------------------ */
void        acq_service_init(void);
void        acq_service_run(void);
acq_state_t acq_service_state(void);
void        acq_service_start(void);

/* ------------------------------------------------------------------ */
/*  Per-channel getters (return last completed acquisition result)      */
/* ------------------------------------------------------------------ */
uint16_t acq_service_get_rms(uint8_t ch);
uint16_t acq_service_get_peak_peak(uint8_t ch);
int16_t  acq_service_get_dc_avg(uint8_t ch);
uint16_t acq_service_get_freq_x100(uint8_t ch);

/** Calibrated value in range −10000..+10000 (int16 returned as int16). */
int16_t  acq_service_get_cal_val(uint8_t ch);

/* ------------------------------------------------------------------ */
/*  Power result getter                                                 */
/* ------------------------------------------------------------------ */
const power_result_t *acq_service_get_power(void);

#ifdef __cplusplus
}
#endif

#endif /* __ACQ_SERVICE_H__ */
