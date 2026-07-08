/**
 * @file  platform_gpio.h
 * @brief Thin GPIO helpers to avoid sprinkling DDL macros everywhere.
 */
#ifndef __PLATFORM_GPIO_H__
#define __PLATFORM_GPIO_H__

#include "hc32_ll.h"

#ifdef __cplusplus
extern "C" {
#endif

static inline void gpio_set(uint8_t port, uint16_t pin)
{
    GPIO_SetPins(port, pin);
}

static inline void gpio_clr(uint8_t port, uint16_t pin)
{
    GPIO_ResetPins(port, pin);
}

static inline uint8_t gpio_read(uint8_t port, uint16_t pin)
{
    return (GPIO_ReadInputPins(port, pin) == PIN_SET) ? 1U : 0U;
}

static inline void gpio_toggle(uint8_t port, uint16_t pin)
{
    GPIO_TogglePins(port, pin);
}

#ifdef __cplusplus
}
#endif

#endif /* __PLATFORM_GPIO_H__ */
