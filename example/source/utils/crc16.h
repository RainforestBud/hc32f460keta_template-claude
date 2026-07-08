/**
 * @file  crc16.h
 * @brief CRC-16/MODBUS using HC32F460 hardware CRC peripheral.
 *
 *        Polynomial : 0x8005
 *        Init value : 0xFFFF
 *        Reflect-in : yes
 *        Reflect-out: yes
 *        XOR-out    : 0x0000
 */
#ifndef __CRC16_H__
#define __CRC16_H__

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Enable the CRC peripheral clock. Call once at startup.
 */
void crc16_init(void);

/**
 * @brief Calculate CRC-16/MODBUS over a byte buffer.
 * @param data  Pointer to data bytes.
 * @param len   Number of bytes.
 * @return CRC16 value.
 *
 * @note Uses HC32 hardware CRC — not re-entrant from ISR context.
 *       Call only from the main loop or a single task context.
 */
uint16_t crc16_modbus(const uint8_t *data, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif /* __CRC16_H__ */
