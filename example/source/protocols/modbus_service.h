/**
 * @file  modbus_service.h
 * @brief Modbus receive/dispatch/transmit state machine.
 *
 *        Wires the UART byte and idle callbacks to the frame parser,
 *        dispatches PDUs, and sends responses.
 *
 *        Usage:
 *          platform_uart_init(921600, modbus_service_rx_byte, modbus_service_rx_idle);
 *          // in main loop:
 *          modbus_service_run();
 */
#ifndef __MODBUS_SERVICE_H__
#define __MODBUS_SERVICE_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MODBUS_RX_BUF_SIZE  (256U)
#define MODBUS_TX_BUF_SIZE  (260U)
#define MODBUS_SLAVE_ADDR   (1U)

/**
 * @brief Called from main loop — processes received frames and sends responses.
 */
void modbus_service_run(void);

/* UART callbacks — pass these to platform_uart_init() */
void modbus_service_rx_byte(uint8_t byte);
void modbus_service_rx_idle(void);

#ifdef __cplusplus
}
#endif

#endif /* __MODBUS_SERVICE_H__ */
