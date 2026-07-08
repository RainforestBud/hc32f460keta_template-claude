/**
 * @file  hc32f4xx.h
 * @brief Device selection wrapper. Included by hc32_ll.h.
 *        HC32F460 is defined via compiler -DHC32F460.
 */
#ifndef __HC32F4XX_H__
#define __HC32F4XX_H__

#ifdef __cplusplus
extern "C" {
#endif

#if defined(HC32F460)
#include "hc32f460keta.h"
#include "system_hc32f460keta.h"
#else
#error "Unsupported device. Define HC32F460 in compiler preprocessor."
#endif

#ifdef __cplusplus
}
#endif

#endif /* __HC32F4XX_H__ */
