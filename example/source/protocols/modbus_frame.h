/**
 * @file  modbus_frame.h
 * @brief Modbus RTU and MBAP (TCP) frame parser and builder.
 *
 *        This layer is framing-only — it does not interpret PDU contents.
 *        CRC is handled by crc16_modbus() from crc16.h.
 */
#ifndef __MODBUS_FRAME_H__
#define __MODBUS_FRAME_H__

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MODBUS_MAX_PDU_LEN   (253U)
#define MODBUS_MAX_ADU_LEN   (260U)   /* MBAP header(7) + PDU(253) */

typedef enum {
    MODBUS_FRAME_RTU  = 0,
    MODBUS_FRAME_MBAP = 1,
} modbus_frame_type_t;

typedef struct {
    modbus_frame_type_t type;
    uint8_t             slave_addr;      /* RTU: from frame; MBAP: unit identifier */
    uint16_t            transaction_id;  /* MBAP only; 0 for RTU */
    const uint8_t      *pdu;             /* points into the parse source buffer */
    uint8_t             pdu_len;
} modbus_frame_t;

/**
 * @brief Parse a raw receive buffer into a modbus_frame_t.
 *        Validates RTU CRC or MBAP length field.
 *
 * @param raw     Buffer received from UART.
 * @param len     Number of bytes.
 * @param out     Filled on success; pdu pointer aliases into @p raw.
 * @return true if frame is valid.
 */
bool modbus_frame_parse(const uint8_t *raw, uint16_t len, modbus_frame_t *out);

/**
 * @brief Build a response ADU into @p out_buf.
 * @param frame    Parsed request (provides type, transaction_id, slave_addr).
 * @param pdu      Response PDU bytes (function code + data).
 * @param pdu_len  Length of @p pdu.
 * @param out_buf  Caller-supplied buffer (size ≥ MODBUS_MAX_ADU_LEN).
 * @return Total bytes written, 0 on error.
 */
uint16_t modbus_frame_build(const modbus_frame_t *frame,
                             const uint8_t *pdu, uint8_t pdu_len,
                             uint8_t *out_buf);

#ifdef __cplusplus
}
#endif

#endif /* __MODBUS_FRAME_H__ */
