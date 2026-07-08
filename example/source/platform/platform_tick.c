#include "platform_tick.h"
#include "board_map.h"
#include "hc32_ll.h"

static volatile uint32_t g_tick_ms = 0U;
static tick_cb_t g_user_cb = NULL;

/* Divisor lookup — ascending order, used to auto-select best fit for 1ms */
static const struct { uint32_t reg; uint32_t div; } k_div_table[] = {
    { TMR0_CLK_DIV1,       1UL   },
    { TMR0_CLK_DIV2,       2UL   },
    { TMR0_CLK_DIV4,       4UL   },
    { TMR0_CLK_DIV8,       8UL   },
    { TMR0_CLK_DIV16,     16UL   },
    { TMR0_CLK_DIV32,     32UL   },
    { TMR0_CLK_DIV64,     64UL   },
    { TMR0_CLK_DIV128,   128UL   },
    { TMR0_CLK_DIV256,   256UL   },
    { TMR0_CLK_DIV512,   512UL   },
    { TMR0_CLK_DIV1024, 1024UL   },
};
#define DIV_TABLE_SIZE ((uint8_t)(sizeof(k_div_table) / sizeof(k_div_table[0])))

static void select_divider(uint32_t pclk0_hz, uint32_t *div_reg, uint16_t *cmp_val)
{
    uint32_t best_reg = TMR0_CLK_DIV256;
    uint32_t best_cmp = 0U;
    uint32_t best_err = 0xFFFFFFFFUL;

    for (uint8_t i = 0U; i < DIV_TABLE_SIZE; i++) {
        uint32_t timer_hz = pclk0_hz / k_div_table[i].div;
        if (timer_hz == 0U) {
            continue;
        }
        /* ideal compare = timer_hz / 1000, rounded */
        uint32_t cmp = (timer_hz + 500U) / 1000U;
        if (cmp == 0U) { cmp = 1U; }
        if (cmp > 65535U) { continue; }
        cmp -= 1U;

        uint32_t actual_us = ((cmp + 1U) * 1000000U) / timer_hz;
        uint32_t err = (actual_us > 1000U) ? (actual_us - 1000U) : (1000U - actual_us);
        if (err < best_err) {
            best_err = err;
            best_reg = k_div_table[i].reg;
            best_cmp = cmp;
        }
    }

    *div_reg  = best_reg;
    *cmp_val  = (uint16_t)best_cmp;
}

void platform_tick_irq_handler(void)
{
    TMR0_ClearStatus(TICK_TMR0, TICK_INT_FLAG);
    g_tick_ms++;
    if (g_user_cb != NULL) {
        g_user_cb();
    }
}

void platform_tick_init(tick_cb_t callback)
{
    stc_tmr0_init_t    stcInit;
    stc_clock_freq_t   stcFreq;
    stc_irq_signin_config_t stcIrq;
    uint32_t div_reg;
    uint16_t cmp_val;

    g_user_cb = callback;

    (void)CLK_GetClockFreq(&stcFreq);
    select_divider(stcFreq.u32Pclk0Freq, &div_reg, &cmp_val);

    FCG_Fcg2PeriphClockCmd(FCG2_PERIPH_TMR0_2, ENABLE);

    (void)TMR0_StructInit(&stcInit);
    stcInit.u32ClockSrc     = TMR0_CLK_SRC_INTERN_CLK;
    stcInit.u32ClockDiv     = div_reg;
    stcInit.u32Func         = TMR0_FUNC_CMP;
    stcInit.u16CompareValue = cmp_val;
    (void)TMR0_Init(TICK_TMR0, TICK_TMR0_CH, &stcInit);

    TMR0_IntCmd(TICK_TMR0, TICK_INT_CMP, ENABLE);

    stcIrq.enIntSrc    = TICK_INT_SRC;
    stcIrq.enIRQn      = TICK_IRQn;
    stcIrq.pfnCallback = &platform_tick_irq_handler;
    (void)INTC_IrqSignIn(&stcIrq);
    NVIC_ClearPendingIRQ(TICK_IRQn);
    NVIC_SetPriority(TICK_IRQn, DDL_IRQ_PRIO_15);
    NVIC_EnableIRQ(TICK_IRQn);

    TMR0_Start(TICK_TMR0, TICK_TMR0_CH);
}

uint32_t platform_tick_ms(void)
{
    return g_tick_ms;
}

void platform_tick_delay_ms(uint32_t ms)
{
    uint32_t start = g_tick_ms;
    while ((g_tick_ms - start) < ms) {
        __NOP();
    }
}
