#include "modbus_frame.h"
#include "crc16.h"
#include <string.h>

/* MBAP header: transaction_id(2) + protocol_id(2) + length(2) + unit_id(1) = 7 bytes */
#define MBAP_HEADER_LEN     (7U)
#define MBAP_PROTOCOL_ID    (0x0000U)
#define RTU_CRC_LEN         (2U)
#define RTU_MIN_LEN         (4U)   /* addr + fc + data + 2 CRC */

bool modbus_frame_parse(const uint8_t *raw, uint16_t len, modbus_frame_t *out)
{
    if ((raw == NULL) || (out == NULL) || (len < RTU_MIN_LEN)) {
        return false;
    }

    /* Detect MBAP: first 2 bytes are transaction id, bytes 2-3 are protocol_id=0 */
    if ((len >= MBAP_HEADER_LEN) &&
        (raw[2U] == 0x00U) && (raw[3U] == 0x00U)) {

        uint16_t mbap_len = (uint16_t)(((uint16_t)raw[4U] << 8U) | raw[5U]);
        /* mbap_len includes unit_id + PDU; total frame = 6 + mbap_len */
        if ((uint16_t)(6U + mbap_len) != len) {
            return false;
        }
        if (mbap_len < 2U) {  /* unit_id + at least 1 byte PDU */
            return false;
        }

        out->type           = MODBUS_FRAME_MBAP;
        out->transaction_id = (uint16_t)(((uint16_t)raw[0U] << 8U) | raw[1U]);
        out->slave_addr     = raw[6U];
        out->pdu            = &raw[7U];
        out->pdu_len        = (uint8_t)(mbap_len - 1U);
        return true;
    }

    /* RTU: addr(1) + PDU(n) + CRC(2), minimum 4 bytes */
    {
        uint16_t crc_received;
        uint16_t crc_calculated;

        crc_received   = (uint16_t)(((uint16_t)raw[len - 2U]) |
                                    ((uint16_t)raw[len - 1U] << 8U));
        crc_calculated = crc16_modbus(raw, (uint16_t)(len - 2U));

        if (crc_received != crc_calculated) {
            return false;
        }

        out->type           = MODBUS_FRAME_RTU;
        out->transaction_id = 0U;
        out->slave_addr     = raw[0U];
        out->pdu            = &raw[1U];
        out->pdu_len        = (uint8_t)(len - RTU_CRC_LEN - 1U);
        return true;
    }
}

uint16_t modbus_frame_build(const modbus_frame_t *frame,
                             const uint8_t *pdu, uint8_t pdu_len,
                             uint8_t *out_buf)
{
    uint16_t total = 0U;

    if ((frame == NULL) || (pdu == NULL) || (out_buf == NULL) || (pdu_len == 0U)) {
        return 0U;
    }

    if (frame->type == MODBUS_FRAME_MBAP) {
        uint16_t mbap_len = (uint16_t)(1U + pdu_len);  /* unit_id + PDU */

        out_buf[0U] = (uint8_t)(frame->transaction_id >> 8U);
        out_buf[1U] = (uint8_t)(frame->transaction_id);
        out_buf[2U] = 0x00U;
        out_buf[3U] = 0x00U;
        out_buf[4U] = (uint8_t)(mbap_len >> 8U);
        out_buf[5U] = (uint8_t)(mbap_len);
        out_buf[6U] = frame->slave_addr;
        (void)memcpy(&out_buf[7U], pdu, pdu_len);
        total = (uint16_t)(7U + pdu_len);
    } else {
        uint16_t crc;

        out_buf[0U] = frame->slave_addr;
        (void)memcpy(&out_buf[1U], pdu, pdu_len);
        crc = crc16_modbus(out_buf, (uint16_t)(1U + pdu_len));
        out_buf[1U + pdu_len]      = (uint8_t)(crc & 0xFFU);
        out_buf[1U + pdu_len + 1U] = (uint8_t)(crc >> 8U);
        total = (uint16_t)(1U + pdu_len + 2U);
    }

    return total;
}
