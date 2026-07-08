/**
 * @file  board_map.h
 * @brief Single source of truth for all hardware pin and peripheral assignments.
 *        No code here — only preprocessor definitions.
 */
#ifndef __BOARD_MAP_H__
#define __BOARD_MAP_H__

#include "hc32_ll.h"

/* ============================================================
 * Clock
 * ============================================================ */
/* External crystal: 8 MHz on PH1/PH0 */
/* MCO1 output: XTAL/2 = 4 MHz → ADS131M08 MCLK */
#define BOARD_MCO1_PORT         GPIO_PORT_A
#define BOARD_MCO1_PIN          GPIO_PIN_08

/* ============================================================
 * ADC: Three ADS131M08 (8 ch each = 24 ch total)
 * All share one DRDY line and one SYNC/RESET line.
 * ============================================================ */
#define ADC1_SPI                CM_SPI1
#define ADC1_CS_PORT            GPIO_PORT_A
#define ADC1_CS_PIN             GPIO_PIN_12

#define ADC2_SPI                CM_SPI3
#define ADC2_CS_PORT            GPIO_PORT_C
#define ADC2_CS_PIN             GPIO_PIN_08

#define ADC3_SPI                CM_SPI4
#define ADC3_CS_PORT            GPIO_PORT_B
#define ADC3_CS_PIN             GPIO_PIN_10

#define ADC_SYNC_PORT           GPIO_PORT_C
#define ADC_SYNC_PIN            GPIO_PIN_09

#define ADC_DRDY_PORT           GPIO_PORT_B
#define ADC_DRDY_PIN            GPIO_PIN_00
#define ADC_DRDY_EXTINT_CH      EXTINT_CH00

/* ============================================================
 * SPI pin-mux (GPIO_SetFunc alternate function numbers)
 * SPI1: PA9=MOSI(F40), PA10=MISO(F41), PA11=SCK(F43), PA12=SS0(F42)
 * SPI3: PB15=MOSI(F40), PC6=MISO(F41), PC7=SCK(F43), PC8=SS0(F42)
 * SPI4: PB12=MOSI(F44), PB13=MISO(F45), PB14=SCK(F47), PB10=SS0(F46)
 * ============================================================ */
#define SPI_BR_PRESCALER        SPI_BR_CLK_DIV4  /* PCLK1/4 ≈ 12.5 MHz */

/* ============================================================
 * RS485 / USART3
 * PB5=RX(F33), PB6=TX(F32), PB7=DE/RE direction control
 * ============================================================ */
#define UART_INSTANCE           CM_USART3
#define UART_BAUD               921600UL
#define UART_DMA                CM_DMA1
#define UART_DMA_CH             DMA_CH3
#define UART_DMA_MX_CH          DMA_MX_CH3
#define UART_AOS_CH             AOS_DMA1_3
#define UART_TX_EVT             EVT_SRC_USART3_TI
#define RS485_DE_PORT           GPIO_PORT_B
#define RS485_DE_PIN            GPIO_PIN_07

/* ============================================================
 * 1ms tick timer: TMR0_2 Channel B → INT047_IRQn
 * ============================================================ */
#define TICK_TMR0               CM_TMR0_2
#define TICK_TMR0_CH            TMR0_CH_B
#define TICK_INT_FLAG           TMR0_FLAG_CMP_B
#define TICK_INT_CMP            TMR0_INT_CMP_B
#define TICK_INT_SRC            INT_SRC_TMR0_2_CMP_B
#define TICK_IRQn               INT047_IRQn

/* ============================================================
 * Modbus frame-end timer: TMR0_1 Channel B (XTAL32, hardware trigger)
 * Started by USART3 RX first byte (USART_HWTRIG_START),
 * cleared by each received byte (USART_HWTRIG_CLR).
 * ============================================================ */
#define MODBUS_TMR0             CM_TMR0_1
#define MODBUS_TMR0_CH          TMR0_CH_B
#define MODBUS_TMR0_CMP_VAL     (9596U - 4U)   /* ~3.5 char times at 921600 baud */

/* ============================================================
 * LED
 * ============================================================ */
#define LED_PORT                GPIO_PORT_A
#define LED_PIN                 GPIO_PIN_15

/* ============================================================
 * IRQ number assignments (must not conflict with each other)
 * HC32F460 has INT000..INT143; some are shared via INT129.
 * ============================================================ */
#define IRQ_DRDY                INT032_IRQn   /* EIRQ0 on PB0 (ADC DRDY) */
#define IRQ_DMA2_TC1            INT129_IRQn   /* shared: DMA2_TC1 (capture done) */
#define IRQ_USART3_RI           INT120_IRQn   /* USART3 RX byte */
#define IRQ_USART3_RTO          INT121_IRQn   /* USART3 RX timeout */
#define IRQ_USART3_TC           INT122_IRQn   /* USART3 TX complete */
#define IRQ_TICK                TICK_IRQn     /* TMR0_2B 1ms */

#endif /* __BOARD_MAP_H__ */
