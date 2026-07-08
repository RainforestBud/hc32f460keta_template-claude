/**
 * @file  platform_spi.h
 * @brief SPI init and blocking transfer helpers for HC32F460 SPI peripheral.
 *
 *        Supports 8-bit and 16-bit data width. Width can be changed at runtime
 *        (needed by ADS131M08: 8-bit for register access, 16-bit for DMA capture).
 */
#ifndef __PLATFORM_SPI_H__
#define __PLATFORM_SPI_H__

#include "hc32_ll.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialise one SPI peripheral as master, SPI mode 1,
 *        PCLK1/4 (~12.5 MHz), 8-bit, MSB first, SS0 active-low.
 * @param spi  CM_SPI1 / CM_SPI3 / CM_SPI4
 */
void platform_spi_init(CM_SPI_TypeDef *spi);

/**
 * @brief Change data width on the fly (8-bit ↔ 16-bit).
 *        Disables SPI, changes DSIZE, then re-enables.
 */
void platform_spi_set_width(CM_SPI_TypeDef *spi, uint32_t data_bits);

/**
 * @brief Block until idle then transfer one 8-bit word.
 * @return Received byte.
 */
uint8_t platform_spi_transfer8(CM_SPI_TypeDef *spi, uint8_t tx);

/**
 * @brief Block until idle then transfer one 16-bit word.
 * @return Received half-word.
 */
uint16_t platform_spi_transfer16(CM_SPI_TypeDef *spi, uint16_t tx);

/**
 * @brief Full-duplex multi-byte blocking transfer (8-bit width).
 * @param tx_buf  TX data (NULL → sends 0x00 for each byte).
 * @param rx_buf  RX buffer (NULL → discard).
 * @param len     Number of bytes.
 */
void platform_spi_transfer(CM_SPI_TypeDef *spi,
                            const uint8_t *tx_buf, uint8_t *rx_buf, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif /* __PLATFORM_SPI_H__ */
