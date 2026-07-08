#include "platform_uart.h"
#include "board_map.h"
#include "platform_gpio.h"
#include "hc32_ll.h"

/* ---- module state ---- */
static uart_rx_byte_cb_t g_rx_byte_cb = NULL;
static uart_rx_idle_cb_t g_rx_idle_cb = NULL;
static volatile bool     g_tx_busy    = false;

/* ---- DE pin helpers ---- */
static inline void rs485_de_tx(void) { gpio_set(RS485_DE_PORT, RS485_DE_PIN); }
static inline void rs485_de_rx(void) { gpio_clr(RS485_DE_PORT, RS485_DE_PIN); }

/* ---- ISR handlers (entry points registered by board_init.c) ---- */

void platform_uart_rx_irq(void)
{
    if (USART_GetStatus(UART_INSTANCE, USART_FLAG_RX_FULL) == SET) {
        uint8_t byte = (uint8_t)USART_ReadData(UART_INSTANCE);
        if (g_rx_byte_cb != NULL) {
            g_rx_byte_cb(byte);
        }
    }
}

void platform_uart_rto_irq(void)
{
    USART_ClearStatus(UART_INSTANCE, USART_FLAG_RX_TIMEOUT);
    if (g_rx_idle_cb != NULL) {
        g_rx_idle_cb();
    }
}

void platform_uart_tc_irq(void)
{
    /* TX complete — release bus */
    if (USART_GetStatus(UART_INSTANCE, USART_FLAG_TX_CPLT) == SET) {
        USART_ClearStatus(UART_INSTANCE, USART_FLAG_TX_CPLT);
        rs485_de_rx();
        g_tx_busy = false;
    }
}

/* ---- DMA1_CH3 BTC ISR (TX DMA block transfer complete) ---- */
/* Registered by board_init.c as a separate IRQ (INT038 / DMA1_BTC3) */
void platform_uart_dma_btc_irq(void)
{
    DMA_ClearTransCompleteStatus(UART_DMA, DMA_TC_CH3);
    /* The USART TC flag will fire platform_uart_tc_irq afterwards */
}

/* ---- init ---- */

void platform_uart_init(uint32_t baud,
                        uart_rx_byte_cb_t on_byte,
                        uart_rx_idle_cb_t on_idle)
{
    stc_usart_uart_init_t stcUartInit;
    stc_dma_init_t        stcDmaInit;

    g_rx_byte_cb = on_byte;
    g_rx_idle_cb = on_idle;

    /* ---- USART3 ---- */
    FCG_Fcg1PeriphClockCmd(FCG1_PERIPH_USART3, ENABLE);

    (void)USART_UART_StructInit(&stcUartInit);
    stcUartInit.u32OverSampleBit    = USART_OVER_SAMPLE_16BIT;
    stcUartInit.u32BitDirection     = USART_LSB;
    stcUartInit.u32StopBit          = USART_STOPBIT_1BIT;
    stcUartInit.u32Parity           = USART_PARITY_NONE;
    stcUartInit.u32DataWidth        = USART_DATA_WIDTH_8BIT;
    stcUartInit.u32ClockDiv         = USART_CLK_DIV4;
    stcUartInit.u32CKOutput         = USART_CK_OUTPUT_DISABLE;
    stcUartInit.u32BaudRate         = baud;
    stcUartInit.u32HWFlowControl    = USART_HW_FLOWCTRL_RTS;
    (void)USART_UART_Init(UART_INSTANCE, &stcUartInit, NULL);

    /* Enable USART RX, TX, RX-timeout */
    USART_FuncCmd(UART_INSTANCE, USART_RX, ENABLE);
    USART_FuncCmd(UART_INSTANCE, USART_TX, ENABLE);
    USART_FuncCmd(UART_INSTANCE, USART_INT_RX, ENABLE);
    USART_FuncCmd(UART_INSTANCE, USART_RX_TIMEOUT, ENABLE);
    USART_FuncCmd(UART_INSTANCE, USART_INT_RX_TIMEOUT, ENABLE);
    /* TX-complete interrupt to detect end of last byte */
    USART_FuncCmd(UART_INSTANCE, USART_INT_TX_CPLT, ENABLE);

    /* ---- DMA1_CH3 for TX ---- */
    FCG_Fcg0PeriphClockCmd(FCG0_PERIPH_DMA1, ENABLE);
    FCG_Fcg0PeriphClockCmd(FCG0_PERIPH_AOS,  ENABLE);

    (void)DMA_StructInit(&stcDmaInit);
    stcDmaInit.u32IntEn        = DMA_INT_ENABLE;
    stcDmaInit.u32BlockSize    = 1U;
    stcDmaInit.u32TransCount   = 0U;            /* set before each TX */
    stcDmaInit.u32DataWidth    = DMA_DATAWIDTH_8BIT;
    stcDmaInit.u32DestAddr     = (uint32_t)(&CM_USART3->TDR);
    stcDmaInit.u32SrcAddr      = 0U;            /* set before each TX */
    stcDmaInit.u32SrcAddrInc   = DMA_SRC_ADDR_INC;
    stcDmaInit.u32DestAddrInc  = DMA_DEST_ADDR_FIX;
    (void)DMA_Init(UART_DMA, UART_DMA_CH, &stcDmaInit);

    /* AOS: DMA1_CH3 trigger ← USART3_TI */
    AOS_SetTriggerEventSrc(UART_AOS_CH, UART_TX_EVT);

    DMA_Cmd(UART_DMA, ENABLE);
}

bool platform_uart_transmit(const uint8_t *data, uint16_t len)
{
    if (g_tx_busy || len == 0U) {
        return false;
    }
    g_tx_busy = true;

    rs485_de_tx();

    /* Reconfigure DMA source address and count */
    DMA_ChCmd(UART_DMA, UART_DMA_CH, DISABLE);
    DMA_SetSrcAddr(UART_DMA, UART_DMA_CH, (uint32_t)data);
    DMA_SetTransCount(UART_DMA, UART_DMA_CH, (uint32_t)len);
    DMA_ClearTransCompleteStatus(UART_DMA, DMA_TC_CH3);
    DMA_ChCmd(UART_DMA, UART_DMA_CH, ENABLE);

    /* Software trigger to send the first byte (subsequent bytes auto-trigger via AOS) */
    DMA_MxChSWTrigger(UART_DMA, UART_DMA_MX_CH);

    return true;
}

bool platform_uart_tx_busy(void)
{
    return g_tx_busy;
}
