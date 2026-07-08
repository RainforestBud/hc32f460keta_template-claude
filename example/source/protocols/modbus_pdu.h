/**
 * @file  modbus_pdu.h
 * @brief Modbus PDU handlers for Function Codes 03, 06, and 16 (0x10).
 *
 *        Each function builds a response PDU in the caller-supplied buffer.
 *        Register data comes from reg_map.h.
 */
#ifndef __MODBUS_PDU_H__
#define __MODBUS_PDU_H__

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Modbus function codes */
#define FC_READ_HOLDING_REGS    (0x03U)
#define FC_WRITE_SINGLE_REG     (0x06U)
#define FC_WRITE_MULTIPLE_REGS  (0x10U)

/* Exception codes */
#define EX_ILLEGAL_FUNCTION     (0x01U)
#define EX_ILLEGAL_DATA_ADDR    (0x02U)
#define EX_ILLEGAL_DATA_VALUE   (0x03U)
#define EX_SERVER_DEVICE_FAIL   (0x04U)

/**
 * @brief Dispatch a PDU to the appropriate handler.
 *        Builds the response PDU (including FC byte) into @p rsp_buf.
 *
 * @param req_pdu   Request PDU (FC + data).
 * @param req_len   Length of request PDU.
 * @param rsp_buf   Output buffer for response PDU.
 * @param rsp_len   Filled with response PDU length.
 * @return true on success (even an exception response counts as success here).
 */
bool modbus_pdu_dispatch(const uint8_t *req_pdu, uint8_t req_len,
                          uint8_t *rsp_buf, uint8_t *rsp_len);

#ifdef __cplusplus
}
#endif

#endif /* __MODBUS_PDU_H__ */
