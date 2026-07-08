#include "modbus_pdu.h"
#include "reg_map.h"
#include <string.h>

/* Build an exception response PDU: FC|0x80, exception code */
static uint8_t exception_rsp(uint8_t fc, uint8_t code, uint8_t *rsp)
{
    rsp[0U] = (uint8_t)(fc | 0x80U);
    rsp[1U] = code;
    return 2U;
}

/* FC03 — Read Holding Registers */
static uint8_t fc03(const uint8_t *req, uint8_t req_len, uint8_t *rsp)
{
    uint16_t start_addr;
    uint16_t qty;
    uint16_t i;
    uint16_t val;

    if (req_len < 5U) {
        return exception_rsp(FC_READ_HOLDING_REGS, EX_ILLEGAL_DATA_VALUE, rsp);
    }
    start_addr = (uint16_t)(((uint16_t)req[1U] << 8U) | req[2U]);
    qty        = (uint16_t)(((uint16_t)req[3U] << 8U) | req[4U]);

    if ((qty == 0U) || (qty > 125U)) {
        return exception_rsp(FC_READ_HOLDING_REGS, EX_ILLEGAL_DATA_VALUE, rsp);
    }

    rsp[0U] = FC_READ_HOLDING_REGS;
    rsp[1U] = (uint8_t)(qty * 2U);

    for (i = 0U; i < qty; i++) {
        if (!reg_map_read((uint16_t)(start_addr + i), &val)) {
            return exception_rsp(FC_READ_HOLDING_REGS, EX_ILLEGAL_DATA_ADDR, rsp);
        }
        rsp[2U + i * 2U]      = (uint8_t)(val >> 8U);
        rsp[2U + i * 2U + 1U] = (uint8_t)(val & 0xFFU);
    }

    return (uint8_t)(2U + qty * 2U);
}

/* FC06 — Write Single Register */
static uint8_t fc06(const uint8_t *req, uint8_t req_len, uint8_t *rsp)
{
    uint16_t addr;
    uint16_t val;

    if (req_len < 5U) {
        return exception_rsp(FC_WRITE_SINGLE_REG, EX_ILLEGAL_DATA_VALUE, rsp);
    }
    addr = (uint16_t)(((uint16_t)req[1U] << 8U) | req[2U]);
    val  = (uint16_t)(((uint16_t)req[3U] << 8U) | req[4U]);

    if (!reg_map_write(addr, val)) {
        return exception_rsp(FC_WRITE_SINGLE_REG, EX_ILLEGAL_DATA_ADDR, rsp);
    }

    /* Echo back request */
    (void)memcpy(rsp, req, 5U);
    return 5U;
}

/* FC16 — Write Multiple Registers */
static uint8_t fc16(const uint8_t *req, uint8_t req_len, uint8_t *rsp)
{
    uint16_t start_addr;
    uint16_t qty;
    uint8_t  byte_count;
    uint16_t vals[64U];
    uint16_t i;

    if (req_len < 6U) {
        return exception_rsp(FC_WRITE_MULTIPLE_REGS, EX_ILLEGAL_DATA_VALUE, rsp);
    }
    start_addr = (uint16_t)(((uint16_t)req[1U] << 8U) | req[2U]);
    qty        = (uint16_t)(((uint16_t)req[3U] << 8U) | req[4U]);
    byte_count = req[5U];

    if ((qty == 0U) || (qty > 64U) || (byte_count != (uint8_t)(qty * 2U)) ||
        (req_len < (uint8_t)(6U + byte_count))) {
        return exception_rsp(FC_WRITE_MULTIPLE_REGS, EX_ILLEGAL_DATA_VALUE, rsp);
    }

    for (i = 0U; i < qty; i++) {
        vals[i] = (uint16_t)(((uint16_t)req[6U + i * 2U] << 8U) | req[7U + i * 2U]);
    }

    if (!reg_map_write_block(start_addr, vals, qty)) {
        return exception_rsp(FC_WRITE_MULTIPLE_REGS, EX_ILLEGAL_DATA_ADDR, rsp);
    }

    rsp[0U] = FC_WRITE_MULTIPLE_REGS;
    rsp[1U] = (uint8_t)(start_addr >> 8U);
    rsp[2U] = (uint8_t)(start_addr & 0xFFU);
    rsp[3U] = (uint8_t)(qty >> 8U);
    rsp[4U] = (uint8_t)(qty & 0xFFU);
    return 5U;
}

bool modbus_pdu_dispatch(const uint8_t *req_pdu, uint8_t req_len,
                          uint8_t *rsp_buf, uint8_t *rsp_len)
{
    if ((req_pdu == NULL) || (rsp_buf == NULL) || (rsp_len == NULL) || (req_len == 0U)) {
        return false;
    }

    switch (req_pdu[0U]) {
    case FC_READ_HOLDING_REGS:
        *rsp_len = fc03(req_pdu, req_len, rsp_buf);
        break;
    case FC_WRITE_SINGLE_REG:
        *rsp_len = fc06(req_pdu, req_len, rsp_buf);
        break;
    case FC_WRITE_MULTIPLE_REGS:
        *rsp_len = fc16(req_pdu, req_len, rsp_buf);
        break;
    default:
        *rsp_len = exception_rsp(req_pdu[0U], EX_ILLEGAL_FUNCTION, rsp_buf);
        break;
    }

    return (*rsp_len > 0U);
}
