#include "app.h"
#include "board_map.h"
#include "platform_tick.h"
#include "platform_spi.h"
#include "platform_uart.h"
#include "ads131m08.h"
#include "ads131m08_capture.h"
#include "crc16.h"
#include "reg_map.h"
#include "param_store.h"
#include "acq_service.h"
#include "cal_store.h"
#include "modbus_service.h"

/* Three ADC device handles — shared with acq_service.c via extern */
ads131m08_t g_adc[3U];

void app_init(void)
{
    const params_t *p;

    /* Hardware-independent init */
    crc16_init();
    param_store_init();
    cal_store_init();
    reg_map_init();

    /* Tick — also registers platform_tick_irq_handler with NVIC */
    platform_tick_init(NULL);

    /* SPI peripheral init (GPIO mux already done in board_init) */
    platform_spi_init(ADC1_SPI);
    platform_spi_init(ADC2_SPI);
    platform_spi_init(ADC3_SPI);

    /* Bind ADC handles to SPI + CS */
    ads131m08_init(&g_adc[0U], ADC1_SPI, ADC1_CS_PORT, ADC1_CS_PIN);
    ads131m08_init(&g_adc[1U], ADC2_SPI, ADC2_CS_PORT, ADC2_CS_PIN);
    ads131m08_init(&g_adc[2U], ADC3_SPI, ADC3_CS_PORT, ADC3_CS_PIN);

    /* Hardware reset (shared SYNC/RESET line) */
    ads131m08_reset();

    /* Configure all three ADCs identically */
    p = param_store_get();
    ads131m08_configure(&g_adc[0U], p->osr, p->power, 0xFFU, true);
    ads131m08_configure(&g_adc[1U], p->osr, p->power, 0xFFU, true);
    ads131m08_configure(&g_adc[2U], p->osr, p->power, 0xFFU, true);

    /* DMA capture engine — switches SPI to 16-bit, routes AOS events */
    acq_service_init();

    /* UART + Modbus service */
    platform_uart_init(UART_BAUD, modbus_service_rx_byte, modbus_service_rx_idle);
}

void app_run(void)
{
    acq_service_run();
    modbus_service_run();
}
