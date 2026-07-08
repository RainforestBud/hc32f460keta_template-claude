#include "platform_spi.h"
#include "hc32_ll_spi.h"
#include "hc32_ll_fcg.h"

/* Which FCG clock bit corresponds to each SPI instance */
static uint32_t spi_fcg_periph(const CM_SPI_TypeDef *spi)
{
    if (spi == CM_SPI1) { return FCG1_PERIPH_SPI1; }
    if (spi == CM_SPI3) { return FCG1_PERIPH_SPI3; }
    return FCG1_PERIPH_SPI4;
}

void platform_spi_init(CM_SPI_TypeDef *spi)
{
    stc_spi_init_t stcInit;

    FCG_Fcg1PeriphClockCmd(spi_fcg_periph(spi), ENABLE);

    (void)SPI_StructInit(&stcInit);
    stcInit.u32WireMode        = SPI_4_WIRE;
    stcInit.u32TransMode       = SPI_FULL_DUPLEX;
    stcInit.u32MasterSlave     = SPI_MASTER;
    stcInit.u32Mode            = SPI_MD_1;            /* CPOL=0, CPHA=1 */
    stcInit.u32DataBits        = SPI_DATA_SIZE_8BIT;
    stcInit.u32BitOrder        = SPI_FIRST_MSB;
    stcInit.u32BaudRatePrescaler = SPI_BR_CLK_DIV4;   /* PCLK1/4 ≈ 12.5 MHz */
    stcInit.u32SuspMode        = SPI_COM_SUSP_FUNC_OFF;
    stcInit.u32FrameLevel      = SPI_1_FRAME;
    (void)SPI_Init(spi, &stcInit);

    /* 1-SCK setup/hold delay */
    SPI_SetSckPolarity(spi, SPI_SCK_POLARITY_LOW);

    SPI_Cmd(spi, ENABLE);
}

void platform_spi_set_width(CM_SPI_TypeDef *spi, uint32_t data_bits)
{
    SPI_Cmd(spi, DISABLE);
    MODIFY_REG32(spi->CFG2, SPI_CFG2_DSIZE, data_bits);
    /* Adjust FIFO threshold to match new word size */
    if (data_bits == SPI_DATA_SIZE_16BIT) {
        MODIFY_REG32(spi->CFG1, SPI_CFG1_FTHLV, SPI_FIFO_THRESHOLD_01);
    } else {
        MODIFY_REG32(spi->CFG1, SPI_CFG1_FTHLV, SPI_FIFO_THRESHOLD_01);
    }
    SPI_Cmd(spi, ENABLE);
}

uint8_t platform_spi_transfer8(CM_SPI_TypeDef *spi, uint8_t tx)
{
    while (SPI_GetStatus(spi, SPI_FLAG_TX_BUF_EMPTY) != SET) {}
    SPI_WriteData(spi, (uint32_t)tx);
    while (SPI_GetStatus(spi, SPI_FLAG_RX_BUF_FULL) != SET) {}
    return (uint8_t)SPI_ReadData(spi);
}

uint16_t platform_spi_transfer16(CM_SPI_TypeDef *spi, uint16_t tx)
{
    while (SPI_GetStatus(spi, SPI_FLAG_TX_BUF_EMPTY) != SET) {}
    SPI_WriteData(spi, (uint32_t)tx);
    while (SPI_GetStatus(spi, SPI_FLAG_RX_BUF_FULL) != SET) {}
    return (uint16_t)SPI_ReadData(spi);
}

void platform_spi_transfer(CM_SPI_TypeDef *spi,
                            const uint8_t *tx_buf, uint8_t *rx_buf, uint16_t len)
{
    for (uint16_t i = 0U; i < len; i++) {
        uint8_t tx = (tx_buf != NULL) ? tx_buf[i] : 0x00U;
        uint8_t rx = platform_spi_transfer8(spi, tx);
        if (rx_buf != NULL) {
            rx_buf[i] = rx;
        }
    }
}
