#include "crc16.h"
#include "hc32_ll.h"
#include "hc32_ll_crc.h"

void crc16_init(void)
{
    FCG_Fcg0PeriphClockCmd(FCG0_PERIPH_CRC, ENABLE);
}

uint16_t crc16_modbus(const uint8_t *data, uint16_t len)
{
    stc_crc_init_t stcCrcInit;
    uint16_t result = 0U;

    stcCrcInit.u32Protocol = CRC_CRC16;
    stcCrcInit.u32InitValue = 0xFFFFUL;
    stcCrcInit.u32RefIn  = CRC_REFIN_ENABLE;
    stcCrcInit.u32RefOut = CRC_REFOUT_ENABLE;
    stcCrcInit.u32XorOut = CRC_XOROUT_DISABLE;

    (void)CRC_Init(&stcCrcInit);
    (void)CRC_CRC16_Calculate(0xFFFFU, CRC_DATA_WIDTH_8BIT, data, (uint32_t)len, &result);

    return result;
}
