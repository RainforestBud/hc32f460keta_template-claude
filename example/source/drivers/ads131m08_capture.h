/**
 * @file  ads131m08_capture.h
 * @brief Triple-ADC synchronous DMA capture engine.
 *
 *        Manages SPI1/SPI3/SPI4 + DMA1/DMA2 + AOS to capture all 24 channels
 *        simultaneously at up to 62 kHz (OSR_64, MCLK=4 MHz).
 *
 *        Hardware pipeline (verified in 32243 project):
 *          DRDY falling edge
 *            → EIRQ0 ISR (capture_drdy_irq_handler)
 *            → enable 6 DMA channels
 *            → write 0x0000 to SPI1/SPI3/SPI4 DR simultaneously
 *            → AOS routes SPRI/SPTI events to the 6 DMA channels
 *            → DMA2_CH1 TC fires when last ADC frame is done
 *            → capture_dma_done_irq_handler() → arm next frame
 *
 *        Caller registers both ISR entry points in board_init.c.
 *        All internal state is file-static in ads131m08_capture.c.
 */
#ifndef __ADS131M08_CAPTURE_H__
#define __ADS131M08_CAPTURE_H__

#include "ads131m08.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CAPTURE_NUM_ADCS        (3U)
#define CAPTURE_FRAME_WORDS     ADS131M08_FRAME_WORDS   /* 10 */
#define CAPTURE_BUF_FRAMES      (1024U)

/* One decoded frame from a single ADC */
typedef struct {
    uint16_t status;
    int32_t  ch[ADS131M08_CHANNELS];   /* sign-extended 24-bit values */
    uint16_t crc;
} capture_frame_t;

/**
 * @brief Initialise DMA1/DMA2 channels, SPI to 16-bit mode, AOS routing.
 *        Must be called after ads131m08_configure() on all three devices.
 *
 * @param dev Array of three ADC handles [ADC1, ADC2, ADC3].
 */
void capture_init(ads131m08_t *dev[CAPTURE_NUM_ADCS]);

/**
 * @brief Arm capture for @p frames samples per ADC, enable DRDY interrupt.
 * @param frames  Number of frames to collect. Must be ≤ CAPTURE_BUF_FRAMES.
 */
void capture_start(uint32_t frames);

/** @brief Disarm capture, disable DRDY path. */
void capture_stop(void);

/** @brief True when the requested number of frames has been captured. */
bool capture_is_done(void);

/** @brief Return current buffered frame count (may be read while capture running). */
uint32_t capture_frame_count(void);

/**
 * @brief Decode and copy one buffered frame.
 * @param idx      Frame index (0 … frame_count-1).
 * @param adc_idx  ADC index (0, 1, or 2).
 * @param out      Decoded output.
 * @return false if idx or adc_idx out of range, or no data yet.
 */
bool capture_get_frame(uint32_t idx, uint8_t adc_idx, capture_frame_t *out);

/** @brief Raw buffer pointer for direct access (no copy). Read-only after capture_is_done(). */
const uint16_t *capture_raw_frame(uint32_t idx, uint8_t adc_idx);

/* ISR entry points — registered by board_init.c */
void capture_drdy_irq_handler(void);
void capture_dma_done_irq_handler(void);

#ifdef __cplusplus
}
#endif

#endif /* __ADS131M08_CAPTURE_H__ */
