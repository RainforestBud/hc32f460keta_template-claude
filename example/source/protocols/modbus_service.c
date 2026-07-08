#include "modbus_service.h"
#include "modbus_frame.h"
#include "modbus_pdu.h"
#include "platform_uart.h"
#include <string.h>

static uint8_t  g_rx_buf[MODBUS_RX_BUF_SIZE];
static uint16_t g_rx_len = 0U;
static uint8_t  g_tx_buf[MODBUS_TX_BUF_SIZE];
static volatile bool g_frame_ready = false;

/* ---- UART callbacks (called from ISR) ---- */

void modbus_service_rx_byte(uint8_t byte)
{
    if (g_frame_ready) {
        return;   /* previous frame not yet processed — drop */
    }
    if (g_rx_len < MODBUS_RX_BUF_SIZE) {
        g_rx_buf[g_rx_len++] = byte;
    }
}

void modbus_service_rx_idle(void)
{
    if (g_rx_len > 0U) {
        g_frame_ready = true;
    }
}

/* ---- Main loop processing ---- */

void modbus_service_run(void)
{
    modbus_frame_t frame;
    uint8_t        rsp_pdu[MODBUS_MAX_PDU_LEN];
    uint8_t        rsp_pdu_len;
    uint16_t       tx_len;

    if (!g_frame_ready) {
        return;
    }

    if (!modbus_frame_parse(g_rx_buf, g_rx_len, &frame)) {
        goto reset;
    }

    /* RTU: check slave address (MBAP does not need address filter) */
    if ((frame.type == MODBUS_FRAME_RTU) &&
        (frame.slave_addr != MODBUS_SLAVE_ADDR)) {
        goto reset;
    }

    if (!modbus_pdu_dispatch(frame.pdu, frame.pdu_len, rsp_pdu, &rsp_pdu_len)) {
        goto reset;
    }

    tx_len = modbus_frame_build(&frame, rsp_pdu, rsp_pdu_len, g_tx_buf);
    if (tx_len > 0U) {
        (void)platform_uart_transmit(g_tx_buf, tx_len);
    }

reset:
    g_rx_len     = 0U;
    g_frame_ready = false;
}
