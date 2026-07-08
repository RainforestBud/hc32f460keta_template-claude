#include "ads131m08.h"
#include "board_map.h"
#include "platform_gpio.h"
#include "platform_spi.h"

/* SPI opcode fields */
#define OPCODE_RREG     (0xA000U)
#define OPCODE_WREG     (0x6000U)
#define ADDR_SHIFT      (7U)

/* OSR encoding: value written to CLOCK[5:2] bits (from ADS131M08 datasheet table) */
static const uint16_t k_osr_bits[] = {
    (uint16_t)(0x0008U << 2U),   /* OSR_32    */
    (uint16_t)(0x0009U << 2U),   /* OSR_64    */
    (uint16_t)(0x0000U << 2U),   /* OSR_128   */
    (uint16_t)(0x0001U << 2U),   /* OSR_256   */
    (uint16_t)(0x0002U << 2U),   /* OSR_512   */
    (uint16_t)(0x0003U << 2U),   /* OSR_1024  */
    (uint16_t)(0x0004U << 2U),   /* OSR_2048  */
    (uint16_t)(0x0005U << 2U),   /* OSR_4096  */
    (uint16_t)(0x0006U << 2U),   /* OSR_8192  */
    (uint16_t)(0x0007U << 2U),   /* OSR_16384 */
};

static inline void cs_low(const ads131m08_t *dev)
{
    gpio_clr(dev->cs_port, dev->cs_pin);
}

static inline void cs_high(const ads131m08_t *dev)
{
    gpio_set(dev->cs_port, dev->cs_pin);
}

/* Send a 16-bit command and return the response word (both bytes via 8-bit SPI) */
static uint16_t send_cmd(const ads131m08_t *dev, uint16_t cmd)
{
    uint8_t hi = platform_spi_transfer8(dev->spi, (uint8_t)(cmd >> 8U));
    uint8_t lo = platform_spi_transfer8(dev->spi, (uint8_t)cmd);
    return (uint16_t)(((uint16_t)hi << 8U) | lo);
}

/* Write in 24-word mode: cmd(2B) pad(1B) data(2B) pad(1B) — required by ADS131M08 */
static void write_reg_24mode(const ads131m08_t *dev, uint8_t reg, uint16_t val)
{
    uint16_t cmd = (uint16_t)(OPCODE_WREG | ((uint16_t)reg << ADDR_SHIFT));

    cs_low(dev);
    (void)platform_spi_transfer8(dev->spi, (uint8_t)(cmd >> 8U));
    (void)platform_spi_transfer8(dev->spi, (uint8_t)cmd);
    (void)platform_spi_transfer8(dev->spi, 0x00U);          /* padding */
    (void)platform_spi_transfer8(dev->spi, (uint8_t)(val >> 8U));
    (void)platform_spi_transfer8(dev->spi, (uint8_t)val);
    (void)platform_spi_transfer8(dev->spi, 0x00U);          /* padding */
    cs_high(dev);
}

/* ============================================================
 * Public API
 * ============================================================ */

void ads131m08_init(ads131m08_t *dev,
                    CM_SPI_TypeDef *spi,
                    uint8_t cs_port, uint16_t cs_pin)
{
    dev->spi     = spi;
    dev->cs_port = cs_port;
    dev->cs_pin  = cs_pin;
    cs_high(dev);
}

void ads131m08_reset(void)
{
    /* SYNC/RESET is shared — pull low briefly then restore high */
    gpio_clr(ADC_SYNC_PORT, ADC_SYNC_PIN);
    for (volatile uint32_t i = 0U; i < 200U; i++) { __NOP(); }
    gpio_set(ADC_SYNC_PORT, ADC_SYNC_PIN);
    for (volatile uint32_t i = 0U; i < 200U; i++) { __NOP(); }
}

uint16_t ads131m08_read_reg(const ads131m08_t *dev, uint8_t reg)
{
    uint16_t cmd = (uint16_t)(OPCODE_RREG | ((uint16_t)reg << ADDR_SHIFT));
    uint8_t  hi, lo;
    uint8_t  i;

    /* Send RREG command — response is in the next frame */
    cs_low(dev);
    (void)send_cmd(dev, cmd);
    cs_high(dev);

    /* Clock out one full response frame to get the register value */
    cs_low(dev);
    hi = platform_spi_transfer8(dev->spi, 0x00U);
    lo = platform_spi_transfer8(dev->spi, 0x00U);
    for (i = 1U; i < ADS131M08_FRAME_WORDS; i++) {
        (void)platform_spi_transfer8(dev->spi, 0x00U);
        (void)platform_spi_transfer8(dev->spi, 0x00U);
    }
    cs_high(dev);

    return (uint16_t)(((uint16_t)hi << 8U) | lo);
}

void ads131m08_write_reg(const ads131m08_t *dev, uint8_t reg, uint16_t val)
{
    write_reg_24mode(dev, reg, val);
}

void ads131m08_configure(const ads131m08_t *dev,
                          ads131m08_osr_t osr,
                          ads131m08_power_t power,
                          uint8_t ch_mask,
                          bool ext_ref)
{
    uint16_t clock_reg;
    uint16_t mode_reg;

    clock_reg  = (uint16_t)((uint16_t)ch_mask << ADS131M08_CLOCK_CH_SHIFT);
    clock_reg |= k_osr_bits[(uint8_t)osr];
    clock_reg |= (uint16_t)power;
    if (ext_ref) {
        clock_reg |= ADS131M08_CLOCK_EXT_REF;
    }

    mode_reg = ADS131M08_MODE_TIMEOUT | ADS131M08_MODE_WLEN_16BIT | ADS131M08_MODE_FILT_TYPE;

    /* SPI must be in 8-bit mode for register access */
    platform_spi_set_width(dev->spi, SPI_DATA_SIZE_8BIT);
    write_reg_24mode(dev, ADS131M08_REG_CLOCK, clock_reg);
    write_reg_24mode(dev, ADS131M08_REG_MODE,  mode_reg);
}

uint16_t ads131m08_read_id(const ads131m08_t *dev)
{
    return ads131m08_read_reg(dev, ADS131M08_REG_ID);
}

void ads131m08_set_channel_mux(const ads131m08_t *dev, uint8_t channel, ads131m08_mux_t mux)
{
    uint8_t addr;

    if (channel >= ADS131M08_CHANNELS) {
        return;
    }
    addr = (uint8_t)(ADS131M08_REG_CH0_CFG + channel * ADS131M08_CH_CFG_STRIDE);
    ads131m08_write_reg(dev, addr, (uint16_t)mux);
}
