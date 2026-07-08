/**
 * @file  ads131m08.h
 * @brief ADS131M08 8-channel 24-bit ADC single-instance driver.
 *
 *        Register-level access only. For high-speed triple-ADC DMA capture
 *        see ads131m08_capture.h.
 *
 *        Usage (initialise once per physical device):
 *          ads131m08_t adc1;
 *          ads131m08_init(&adc1, CM_SPI1, GPIO_PORT_A, GPIO_PIN_12);
 *          ads131m08_configure(&adc1, ADS131M08_OSR_64, ADS131M08_POWER_HR2, 0xFF, true);
 */
#ifndef __ADS131M08_H__
#define __ADS131M08_H__

#include "hc32_ll.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================
 * Register addresses
 * ============================================================ */
#define ADS131M08_REG_ID        (0x00U)
#define ADS131M08_REG_STATUS    (0x01U)
#define ADS131M08_REG_MODE      (0x02U)
#define ADS131M08_REG_CLOCK     (0x03U)
#define ADS131M08_REG_GAIN1     (0x04U)
#define ADS131M08_REG_GAIN2     (0x05U)
#define ADS131M08_REG_CFG       (0x06U)
#define ADS131M08_REG_CH0_CFG   (0x09U)  /* CH_CFG stride = 5 */
#define ADS131M08_CH_CFG_STRIDE (5U)

/* ============================================================
 * CLOCK register bit definitions
 * ============================================================ */
#define ADS131M08_CLOCK_EXT_REF     (0x0040U)
#define ADS131M08_CLOCK_OSR_MASK    (0x003CU)
#define ADS131M08_CLOCK_PWR_MASK    (0x0003U)
#define ADS131M08_CLOCK_CH_SHIFT    (8U)

/* ============================================================
 * MODE register bit definitions
 * ============================================================ */
#define ADS131M08_MODE_TIMEOUT      (0x0010U)
#define ADS131M08_MODE_WLEN_16BIT   (0x0000U)
#define ADS131M08_MODE_FILT_TYPE    (0x0020U)

/* ============================================================
 * SPI frame parameters (16-bit word mode)
 * Frame: status(1) + data(8) + CRC(1) = 10 words
 * ============================================================ */
#define ADS131M08_CHANNELS          (8U)
#define ADS131M08_FRAME_WORDS       (10U)   /* 1 status + 8 data + 1 CRC */
#define ADS131M08_TX_KICK_WORDS     (1U)    /* CPU kicks the first TX word */
#define ADS131M08_TX_DMA_WORDS      (ADS131M08_FRAME_WORDS - ADS131M08_TX_KICK_WORDS)

/* ============================================================
 * Enumerations
 * ============================================================ */
typedef enum {
    ADS131M08_OSR_32    = 0,
    ADS131M08_OSR_64    = 1,
    ADS131M08_OSR_128   = 2,
    ADS131M08_OSR_256   = 3,
    ADS131M08_OSR_512   = 4,
    ADS131M08_OSR_1024  = 5,
    ADS131M08_OSR_2048  = 6,
    ADS131M08_OSR_4096  = 7,
    ADS131M08_OSR_8192  = 8,
    ADS131M08_OSR_16384 = 9,
} ads131m08_osr_t;

typedef enum {
    ADS131M08_POWER_VLP = 0,
    ADS131M08_POWER_LP  = 1,
    ADS131M08_POWER_HR  = 2,
    ADS131M08_POWER_HR2 = 3,
} ads131m08_power_t;

typedef enum {
    ADS131M08_MUX_AINP_AINN  = 0,
    ADS131M08_MUX_INPUT_SHORT = 1,
    ADS131M08_MUX_TEST_SIGNAL = 2,
    ADS131M08_MUX_TEMP_SENSOR = 3,
} ads131m08_mux_t;

/* ============================================================
 * Device handle — one per physical IC
 * ============================================================ */
typedef struct {
    CM_SPI_TypeDef *spi;
    uint8_t         cs_port;
    uint16_t        cs_pin;
} ads131m08_t;

/* ============================================================
 * Public API
 * ============================================================ */

/**
 * @brief Bind SPI and CS pin to a device handle.
 *        CS is set high (deselected) immediately.
 */
void ads131m08_init(ads131m08_t *dev,
                    CM_SPI_TypeDef *spi,
                    uint8_t cs_port, uint16_t cs_pin);

/**
 * @brief Pulse SYNC/RESET low then high to reset the ADC.
 *        SYNC port/pin come from board_map.h (ADC_SYNC_PORT / ADC_SYNC_PIN).
 *        Shared across all three ADCs on the board.
 */
void ads131m08_reset(void);

/**
 * @brief Read one 16-bit register (8-bit SPI word mode).
 */
uint16_t ads131m08_read_reg(const ads131m08_t *dev, uint8_t reg);

/**
 * @brief Write one 16-bit register.
 *        Uses 24-bit word mode (cmd + pad + data + pad) as required by the device.
 */
void ads131m08_write_reg(const ads131m08_t *dev, uint8_t reg, uint16_t val);

/**
 * @brief Configure CLOCK and MODE registers in one call.
 *
 * @param osr       Over-sampling ratio
 * @param power     Power mode
 * @param ch_mask   Bitmask of enabled channels (bit0=CH1 … bit7=CH8)
 * @param ext_ref   true = external voltage reference
 */
void ads131m08_configure(const ads131m08_t *dev,
                          ads131m08_osr_t osr,
                          ads131m08_power_t power,
                          uint8_t ch_mask,
                          bool ext_ref);

/**
 * @brief Read the device ID register.
 */
uint16_t ads131m08_read_id(const ads131m08_t *dev);

/**
 * @brief Set the input mux for one channel.
 */
void ads131m08_set_channel_mux(const ads131m08_t *dev, uint8_t channel, ads131m08_mux_t mux);

#ifdef __cplusplus
}
#endif

#endif /* __ADS131M08_H__ */
