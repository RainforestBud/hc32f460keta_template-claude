/**
 * @file  platform_uart.h
 * @brief RS485 USART3 driver — DMA TX, ISR RX, hardware frame-timeout.
 *
 *        - TX: set DE high → arm DMA1_CH3 → SW trigger → ISR clears DE on TC
 *        - RX: ISR byte callback + RTO (receive timeout) idle callback
 *        - Frame timeout: TMR0_1B driven by USART3 RX hardware trigger
 */
#ifndef __PLATFORM_UART_H__
#define __PLATFORM_UART_H__

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Called from USART3_RI IRQ for every received byte. */
typedef void (*uart_rx_byte_cb_t)(uint8_t byte);

/** Called from USART3_RTO IRQ when the inter-frame gap has elapsed. */
typedef void (*uart_rx_idle_cb_t)(void);

/**
 * @brief Init USART3 at given baud rate, set up DMA1_CH3 for TX,
 *        enable RX byte + RTO interrupts, enable frame-gap timer TMR0_1B.
 *
 * @param baud       Baud rate (e.g. 921600).
 * @param on_byte    Callback invoked per received byte (from ISR — keep short).
 * @param on_idle    Callback invoked on RTO (end of frame — from ISR).
 */
void platform_uart_init(uint32_t baud,
                        uart_rx_byte_cb_t on_byte,
                        uart_rx_idle_cb_t on_idle);

/**
 * @brief Start DMA-backed TX. Returns false if a TX is still in progress.
 *        Data pointed to by @p data must remain valid until transmission ends.
 */
bool platform_uart_transmit(const uint8_t *data, uint16_t len);

/** @brief True while a TX DMA transfer is active. */
bool platform_uart_tx_busy(void);

/* ISR entry points — registered in board_init.c, do not call from app. */
void platform_uart_rx_irq(void);
void platform_uart_rto_irq(void);
void platform_uart_tc_irq(void);

#ifdef __cplusplus
}
#endif

#endif /* __PLATFORM_UART_H__ */
