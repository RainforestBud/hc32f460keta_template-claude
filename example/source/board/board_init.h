/**
 * @file  board_init.h
 * @brief One-shot hardware initialisation. Call board_init() before anything else.
 *
 *        board_init() is the ONLY place in the project that calls GPIO_SetFunc,
 *        CLK_PLLInit, INTC_IrqSignIn, etc. Upper layers work through
 *        platform_* and driver APIs.
 */
#ifndef __BOARD_INIT_H__
#define __BOARD_INIT_H__

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Full hardware bring-up sequence:
 *        SRAM wait → EFM wait → clock (100 MHz PLL) → GPIO mux →
 *        SPI1/3/4 → USART3 → DMA → AOS → IRQ registration
 *
 *        Execution order matters — call first in main().
 */
void board_init(void);

#ifdef __cplusplus
}
#endif

#endif /* __BOARD_INIT_H__ */
