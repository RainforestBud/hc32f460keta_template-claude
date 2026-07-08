/**
 * @file  board_init.c
 * @brief Hardware bring-up. Replaces all XHCode App_*Cfg() functions.
 *
 *        All INTC_IrqSignIn() calls are here so IRQ assignments are visible
 *        in one place. ISR function pointers are declared by each module.
 */
#include "board_init.h"
#include "board_map.h"
#include "hc32_ll.h"

/* ISR entry points declared by each module (defined in their own .c files) */
extern void capture_drdy_irq_handler(void);
extern void capture_dma_done_irq_handler(void);
extern void platform_uart_rx_irq(void);
extern void platform_uart_rto_irq(void);
extern void platform_uart_tc_irq(void);
extern void platform_uart_dma_btc_irq(void);
extern void platform_tick_irq_handler(void);

/* ============================================================
 * Clock
 * XTAL 8 MHz → PLL (M=1, N=25, P=2) → 100 MHz SYSCLK
 * MCO1 on PA8 = XTAL / 2 = 4 MHz (ADS131M08 MCLK)
 * ============================================================ */
static void clk_init(void)
{
    stc_clock_xtal_init_t stcXtal;
    stc_clock_pll_init_t  stcPll;

    /* 1. EFM: 5 wait cycles required at 100 MHz */
    EFM_SetWaitCycle(EFM_WAIT_CYCLE5);

    /* 2. SRAM: 1 wait cycle for write, 1 for read at 100 MHz */
    SRAM_SetWaitCycle(SRAM_SRAM_ALL, SRAM_WAIT_CYCLE1, SRAM_WAIT_CYCLE1);

    /* 3. Start XTAL oscillator */
    (void)CLK_XtalStructInit(&stcXtal);
    stcXtal.u8State  = CLK_XTAL_ON;
    stcXtal.u8Drv    = CLK_XTAL_DRV_HIGH;
    stcXtal.u8Mode   = CLK_XTAL_MD_OSC;
    stcXtal.u8StableTime = CLK_XTAL_STB_2MS;
    (void)CLK_XtalInit(&stcXtal);

    /* 4. Configure PLL: 8 MHz / 1 × 25 / 2 = 100 MHz */
    (void)CLK_PLLStructInit(&stcPll);
    stcPll.u8PLLState           = CLK_PLL_ON;
    stcPll.PLLCFGR_f.PLLM      = 1U  - 1U;   /* /1 → 8 MHz VCO input  */
    stcPll.PLLCFGR_f.PLLN      = 25U - 1U;   /* ×25 → 200 MHz VCO     */
    stcPll.PLLCFGR_f.PLLP      = 2U  - 1U;   /* /2 → 100 MHz PLLP     */
    stcPll.PLLCFGR_f.PLLQ      = 2U  - 1U;
    stcPll.PLLCFGR_f.PLLR      = 2U  - 1U;
    stcPll.PLLCFGR_f.PLLSRC    = 0U;          /* XTAL as PLL source */
    CLK_SetPLLSrc(CLK_PLLSRC_XTAL);
    (void)CLK_PLLInit(&stcPll);

    /* 5. Configure bus clocks: HCLK=100 MHz, PCLK0=100 MHz, PCLK1=50 MHz,
     *    PCLK2=50 MHz, PCLK3=50 MHz, PCLK4=50 MHz                     */
    CLK_SetClockDiv(CLK_BUS_CLK_ALL,
                    CLK_HCLK_DIV1  | CLK_PCLK0_DIV1 | CLK_PCLK1_DIV2 |
                    CLK_PCLK2_DIV4 | CLK_PCLK3_DIV4 | CLK_PCLK4_DIV2 |
                    CLK_EXCLK_DIV2);

    /* 6. Switch SYSCLK to PLL */
    CLK_SetSysClockSrc(CLK_SYSCLK_SRC_PLL);

    /* 7. MCO1 = XTAL / 2 = 4 MHz → PA8 (ADS131M08 MCLK) */
    CLK_MCOConfig(CLK_MCO1, CLK_MCO_SRC_XTAL, CLK_MCO_DIV2);
    CLK_MCOCmd(CLK_MCO1, ENABLE);
}

/* ============================================================
 * GPIO pin-mux
 * All alternate function assignments in one place.
 * ============================================================ */
static void gpio_init(void)
{
    stc_gpio_init_t stcGpio;

    /* --- SPI1: PA9=MOSI(F40), PA10=MISO(F41), PA11=SCK(F43), PA12=SS0(F42) --- */
    GPIO_SetFunc(GPIO_PORT_A, GPIO_PIN_09, GPIO_FUNC_40);
    GPIO_SetFunc(GPIO_PORT_A, GPIO_PIN_10, GPIO_FUNC_41);
    GPIO_SetFunc(GPIO_PORT_A, GPIO_PIN_11, GPIO_FUNC_43);
    GPIO_SetFunc(GPIO_PORT_A, GPIO_PIN_12, GPIO_FUNC_42);

    /* --- SPI3: PB15=MOSI(F40), PC6=MISO(F41), PC7=SCK(F43), PC8=SS0(F42) --- */
    GPIO_SetFunc(GPIO_PORT_B, GPIO_PIN_15, GPIO_FUNC_40);
    GPIO_SetFunc(GPIO_PORT_C, GPIO_PIN_06, GPIO_FUNC_41);
    GPIO_SetFunc(GPIO_PORT_C, GPIO_PIN_07, GPIO_FUNC_43);
    GPIO_SetFunc(GPIO_PORT_C, GPIO_PIN_08, GPIO_FUNC_42);

    /* --- SPI4: PB12=MOSI(F44), PB13=MISO(F45), PB14=SCK(F47), PB10=SS0(F46) --- */
    GPIO_SetFunc(GPIO_PORT_B, GPIO_PIN_12, GPIO_FUNC_44);
    GPIO_SetFunc(GPIO_PORT_B, GPIO_PIN_13, GPIO_FUNC_45);
    GPIO_SetFunc(GPIO_PORT_B, GPIO_PIN_14, GPIO_FUNC_47);
    GPIO_SetFunc(GPIO_PORT_B, GPIO_PIN_10, GPIO_FUNC_46);

    /* --- USART3: PB5=RX(F33), PB6=TX(F32) --- */
    GPIO_SetFunc(GPIO_PORT_B, GPIO_PIN_05, GPIO_FUNC_33);
    GPIO_SetFunc(GPIO_PORT_B, GPIO_PIN_06, GPIO_FUNC_32);

    /* --- MCO1 output: PA8(F1) — ADS131M08 MCLK --- */
    GPIO_SetFunc(GPIO_PORT_A, GPIO_PIN_08, GPIO_FUNC_1);

    /* --- DRDY: PB0 as external interrupt input (no pull, no filter) --- */
    (void)GPIO_StructInit(&stcGpio);
    stcGpio.u16ExInt = PIN_EXINT_ON;
    stcGpio.u16PullUp = PIN_PU_OFF;
    (void)GPIO_Init(GPIO_PORT_B, GPIO_PIN_00, &stcGpio);

    /* --- GPIO outputs: PC9=SYNC, PA15=LED, PB7=DE/RE --- */
    (void)GPIO_StructInit(&stcGpio);
    stcGpio.u16PinDir = PIN_DIR_OUT;
    stcGpio.u16PinState = PIN_STAT_RST;
    (void)GPIO_Init(GPIO_PORT_C, GPIO_PIN_09, &stcGpio); /* ADC SYNC */
    (void)GPIO_Init(GPIO_PORT_A, GPIO_PIN_15, &stcGpio); /* LED */
    (void)GPIO_Init(GPIO_PORT_B, GPIO_PIN_07, &stcGpio); /* RS485 DE */
}

/* ============================================================
 * External interrupt: DRDY falling edge (PB0 / EIRQ0)
 * ============================================================ */
static void eirq_init(void)
{
    stc_extint_init_t stcExtInt;

    (void)EXTINT_StructInit(&stcExtInt);
    stcExtInt.u32Filter      = EXTINT_FILTER_OFF;
    stcExtInt.u32FilterClock = EXTINT_FCLK_DIV1;
    stcExtInt.u32Edge        = EXTINT_TRIG_FALLING;
    (void)EXTINT_Init(EXTINT_CH00, &stcExtInt);
}

/* ============================================================
 * Modbus frame-gap timer: TMR0_1B driven by USART3 RX
 * XTAL32 / div1, compare = 9596 → ~3.5 char-times at 921600 baud
 * Hardware starts timer on first RX byte, clears on each RX byte.
 * ============================================================ */
static void modbus_timer_init(void)
{
    stc_tmr0_init_t stcTmr0;

    FCG_Fcg2PeriphClockCmd(FCG2_PERIPH_TMR0_1, ENABLE);

    (void)TMR0_StructInit(&stcTmr0);
    stcTmr0.u32ClockSrc     = TMR0_CLK_SRC_XTAL32;
    stcTmr0.u32ClockDiv     = TMR0_CLK_DIV1;
    stcTmr0.u32Func         = TMR0_FUNC_CMP;
    stcTmr0.u16CompareValue = MODBUS_TMR0_CMP_VAL;
    (void)TMR0_Init(MODBUS_TMR0, MODBUS_TMR0_CH, &stcTmr0);

    /* Hardware trigger: started by USART3 RX first byte, cleared by each byte */
    TMR0_HWStartCondCmd(MODBUS_TMR0, MODBUS_TMR0_CH, ENABLE);
    TMR0_HWClearCondCmd(MODBUS_TMR0, MODBUS_TMR0_CH, ENABLE);
    /* Note: TMR0 RTO interrupt is generated via USART3_RTO, not TMR0 CMP */
}

/* ============================================================
 * IRQ registration — all INTC_IrqSignIn calls in one place
 * Priority numbers follow the verified 32243 project.
 * ============================================================ */
static void irq_init(void)
{
    stc_irq_signin_config_t stcIrq;

    /* DRDY falling edge → start DMA capture */
    stcIrq.enIntSrc    = INT_SRC_PORT_EIRQ0;
    stcIrq.enIRQn      = IRQ_DRDY;
    stcIrq.pfnCallback = &capture_drdy_irq_handler;
    (void)INTC_IrqSignIn(&stcIrq);
    NVIC_ClearPendingIRQ(IRQ_DRDY);
    NVIC_SetPriority(IRQ_DRDY, DDL_IRQ_PRIO_15);
    NVIC_EnableIRQ(IRQ_DRDY);

    /* DMA2_TC1 (ADC#3 RX complete, shared) → capture done */
    INTC_ShareIrqCmd(INT_SRC_DMA2_TC1, ENABLE);
    NVIC_ClearPendingIRQ(IRQ_DMA2_TC1);
    NVIC_SetPriority(IRQ_DMA2_TC1, DDL_IRQ_PRIO_04);
    NVIC_EnableIRQ(IRQ_DMA2_TC1);

    /* USART3 RX byte */
    stcIrq.enIntSrc    = INT_SRC_USART3_RI;
    stcIrq.enIRQn      = IRQ_USART3_RI;
    stcIrq.pfnCallback = &platform_uart_rx_irq;
    (void)INTC_IrqSignIn(&stcIrq);
    NVIC_ClearPendingIRQ(IRQ_USART3_RI);
    NVIC_SetPriority(IRQ_USART3_RI, DDL_IRQ_PRIO_15);
    NVIC_EnableIRQ(IRQ_USART3_RI);

    /* USART3 RX timeout (frame boundary) */
    stcIrq.enIntSrc    = INT_SRC_USART3_RTO;
    stcIrq.enIRQn      = IRQ_USART3_RTO;
    stcIrq.pfnCallback = &platform_uart_rto_irq;
    (void)INTC_IrqSignIn(&stcIrq);
    NVIC_ClearPendingIRQ(IRQ_USART3_RTO);
    NVIC_SetPriority(IRQ_USART3_RTO, DDL_IRQ_PRIO_15);
    NVIC_EnableIRQ(IRQ_USART3_RTO);

    /* USART3 TX complete (release DE) */
    stcIrq.enIntSrc    = INT_SRC_USART3_TCI;
    stcIrq.enIRQn      = IRQ_USART3_TC;
    stcIrq.pfnCallback = &platform_uart_tc_irq;
    (void)INTC_IrqSignIn(&stcIrq);
    NVIC_ClearPendingIRQ(IRQ_USART3_TC);
    NVIC_SetPriority(IRQ_USART3_TC, DDL_IRQ_PRIO_15);
    NVIC_EnableIRQ(IRQ_USART3_TC);

    /* DMA1_BTC3 (UART TX DMA block done) */
    stcIrq.enIntSrc    = INT_SRC_DMA1_BTC3;
    stcIrq.enIRQn      = INT038_IRQn;
    stcIrq.pfnCallback = &platform_uart_dma_btc_irq;
    (void)INTC_IrqSignIn(&stcIrq);
    NVIC_ClearPendingIRQ(INT038_IRQn);
    NVIC_SetPriority(INT038_IRQn, DDL_IRQ_PRIO_15);
    NVIC_EnableIRQ(INT038_IRQn);

    /* 1ms tick (TMR0_2B) — registered inside platform_tick_init() */
}

/* ============================================================
 * Public entry point
 * ============================================================ */
void board_init(void)
{
    clk_init();
    gpio_init();
    eirq_init();
    modbus_timer_init();
    irq_init();
}
