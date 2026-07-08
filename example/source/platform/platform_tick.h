/**
 * @file  platform_tick.h
 * @brief 1 ms system tick via TMR0_2 Channel B.
 */
#ifndef __PLATFORM_TICK_H__
#define __PLATFORM_TICK_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*tick_cb_t)(void);

/**
 * @brief Initialise TMR0_2B for 1 ms, register IRQ (INT047, priority 15).
 *        Starts automatically. Optionally registers a user callback.
 */
void platform_tick_init(tick_cb_t callback);

/** @brief Return elapsed milliseconds since platform_tick_init(). */
uint32_t platform_tick_ms(void);

/** @brief Blocking delay. */
void platform_tick_delay_ms(uint32_t ms);

/* Called from IRQ vector — do not call from application code. */
void platform_tick_irq_handler(void);

#ifdef __cplusplus
}
#endif

#endif /* __PLATFORM_TICK_H__ */
