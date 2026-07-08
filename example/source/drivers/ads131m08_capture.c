/**
 * @file  ads131m08_capture.c
 * @brief Triple-ADC DMA capture engine.
 *
 *        The DRDY ISR and DMA done ISR contain timing-critical code verified
 *        in the 32243 project. Do not add latency to these two functions.
 *
 *        DMA channel mapping (hard-wired by SPI peripheral layout):
 *          ADC0/SPI1: DMA1_CH0(RX) ← SPI1_SPRI,  DMA1_CH1(TX) ← SPI1_SPTI
 *          ADC1/SPI3: DMA1_CH2(RX) ← SPI3_SPRI,  DMA2_CH0(TX) ← SPI3_SPTI
 *          ADC2/SPI4: DMA2_CH1(RX) ← SPI4_SPRI,  DMA2_CH2(TX) ← SPI4_SPTI
 *
 *        Only DMA2_CH1 TC generates an interrupt (shared IRQ INT129).
 */
#include "ads131m08_capture.h"
#include "board_map.h"
#include "platform_gpio.h"
#include "platform_spi.h"
#include "hc32_ll.h"

/* ============================================================
 * Direct register access for timing-critical ISR paths
 * Matches verified 32243 code exactly.
 * ============================================================ */
#define DMA_CH_REG(reg_base, ch) \
    (*(__IO uint32_t *)((uint32_t)(&(reg_base)) + ((uint32_t)(ch) * 0x40UL)))

#define DMA_DTCTL_VAL(block, count) \
    (((uint32_t)(block) & DMA_DTCTL_BLKSIZE) | ((uint32_t)(count) << DMA_DTCTL_CNT_POS))

#define FRAME_DTCTL(n) DMA_DTCTL_VAL(1U, (n))

/* DMA channel bit masks for CHEN register */
#define DMA1_TRIPLE_MASK  (DMA_MX_CH0 | DMA_MX_CH1 | DMA_MX_CH2)
#define DMA2_TRIPLE_MASK  (DMA_MX_CH0 | DMA_MX_CH1 | DMA_MX_CH2)

/* Shared TC/BTC status clear masks */
#define DMA1_TRIPLE_FLAGS (DMA_FLAG_TC_CH0 | DMA_FLAG_BTC_CH0 | \
                           DMA_FLAG_TC_CH1 | DMA_FLAG_BTC_CH1 | \
                           DMA_FLAG_TC_CH2 | DMA_FLAG_BTC_CH2)
#define DMA2_TRIPLE_FLAGS DMA1_TRIPLE_FLAGS

/* ============================================================
 * Module-private state
 * ============================================================ */
static ads131m08_t *g_dev[CAPTURE_NUM_ADCS];

/* Triple-buffered RX storage — 3 ADCs × N frames × 10 words */
static uint16_t g_buf[CAPTURE_NUM_ADCS][CAPTURE_BUF_FRAMES][CAPTURE_FRAME_WORDS];

/* Single zero-word shared across all TX DMA channels */
static const uint16_t g_tx_dummy = 0U;

static volatile uint32_t g_write_idx   = 0U;
static volatile uint32_t g_count       = 0U;
static volatile uint32_t g_target      = 0U;
static volatile bool     g_enabled     = false;
static volatile bool     g_busy        = false;
static volatile bool     g_armed       = false;
static volatile bool     g_done        = false;

/* ============================================================
 * Static helpers
 * ============================================================ */

static void dma_all_channels_cmd(bool enable)
{
    if (enable) {
        CM_DMA1->CHEN |= DMA1_TRIPLE_MASK;
        CM_DMA2->CHEN |= DMA2_TRIPLE_MASK;
    } else {
        CM_DMA1->CHEN &= ~DMA1_TRIPLE_MASK;
        CM_DMA2->CHEN &= ~DMA2_TRIPLE_MASK;
    }
}

/* Update DMA destination addresses and transfer counts for the next frame slot.
 * Uses direct register writes for minimum ISR latency (same as verified 32243). */
static bool arm_frame(void)
{
    uint32_t wi = g_write_idx;

    if (g_done || (wi >= g_target) || (wi >= CAPTURE_BUF_FRAMES)) {
        return false;
    }

    g_armed = false;

    /* ADC0: DMA1_CH0(RX), DMA1_CH1(TX) */
    DMA_CH_REG(CM_DMA1->DAR0,   DMA_CH0) = (uint32_t)&g_buf[0U][wi][0U];
    DMA_CH_REG(CM_DMA1->DTCTL0, DMA_CH0) = FRAME_DTCTL(CAPTURE_FRAME_WORDS);
    DMA_CH_REG(CM_DMA1->DTCTL0, DMA_CH1) = FRAME_DTCTL(ADS131M08_TX_DMA_WORDS);

    /* ADC1: DMA1_CH2(RX), DMA2_CH0(TX) */
    DMA_CH_REG(CM_DMA1->DAR0,   DMA_CH2) = (uint32_t)&g_buf[1U][wi][0U];
    DMA_CH_REG(CM_DMA1->DTCTL0, DMA_CH2) = FRAME_DTCTL(CAPTURE_FRAME_WORDS);
    DMA_CH_REG(CM_DMA2->DTCTL0, DMA_CH0) = FRAME_DTCTL(ADS131M08_TX_DMA_WORDS);

    /* ADC2: DMA2_CH1(RX), DMA2_CH2(TX) */
    DMA_CH_REG(CM_DMA2->DAR0,   DMA_CH1) = (uint32_t)&g_buf[2U][wi][0U];
    DMA_CH_REG(CM_DMA2->DTCTL0, DMA_CH1) = FRAME_DTCTL(CAPTURE_FRAME_WORDS);
    DMA_CH_REG(CM_DMA2->DTCTL0, DMA_CH2) = FRAME_DTCTL(ADS131M08_TX_DMA_WORDS);

    /* Clear all DMA TC/BTC flags before enabling channels */
    CM_DMA1->INTCLR1 = DMA1_TRIPLE_FLAGS;
    CM_DMA2->INTCLR1 = DMA2_TRIPLE_FLAGS;

    g_armed = true;
    return true;
}

/* Called from DRDY ISR — must be as short as possible.
 * Enable 6 DMA channels then write 0x0000 to all 3 SPI DR simultaneously. */
static void kick_frame(void)
{
    dma_all_channels_cmd(true);
    g_dev[0U]->spi->DR = 0x0000U;
    g_dev[1U]->spi->DR = 0x0000U;
    g_dev[2U]->spi->DR = 0x0000U;
}

/* Called from DMA done ISR — advance write pointer, arm next frame */
static void frame_done(void)
{
    CM_DMA1->INTCLR1 = DMA1_TRIPLE_FLAGS;
    CM_DMA2->INTCLR1 = DMA2_TRIPLE_FLAGS;
    dma_all_channels_cmd(false);

    g_busy = false;
    g_count++;
    g_write_idx++;

    if (g_write_idx >= g_target) {
        g_done    = true;
        g_enabled = false;
        g_armed   = false;
    } else if (g_enabled) {
        if (!arm_frame()) {
            g_enabled = false;
        }
    }
}

/* ============================================================
 * Public API
 * ============================================================ */

void capture_init(ads131m08_t *dev[CAPTURE_NUM_ADCS])
{
    stc_dma_init_t dma_init;
    uint8_t i;

    for (i = 0U; i < CAPTURE_NUM_ADCS; i++) {
        g_dev[i] = dev[i];
    }

    FCG_Fcg0PeriphClockCmd(FCG0_PERIPH_DMA1 | FCG0_PERIPH_DMA2 | FCG0_PERIPH_AOS, ENABLE);
    DMA_Cmd(CM_DMA1, ENABLE);
    DMA_Cmd(CM_DMA2, ENABLE);
    dma_all_channels_cmd(false);

    /* Switch all three SPIs from 8-bit (register mode) to 16-bit (capture mode) */
    for (i = 0U; i < CAPTURE_NUM_ADCS; i++) {
        platform_spi_set_width(g_dev[i]->spi, SPI_DATA_SIZE_16BIT);
        SPI_IntCmd(g_dev[i]->spi, SPI_INT_RX_BUF_FULL | SPI_INT_TX_BUF_EMPTY, ENABLE);
    }

    /* ---- AOS event routing ---- */
    /* ADC0/SPI1 */
    AOS_SetTriggerEventSrc(AOS_DMA1_0, EVT_SRC_SPI1_SPRI);
    AOS_SetTriggerEventSrc(AOS_DMA1_1, EVT_SRC_SPI1_SPTI);
    /* ADC1/SPI3 */
    AOS_SetTriggerEventSrc(AOS_DMA1_2, EVT_SRC_SPI3_SPRI);
    AOS_SetTriggerEventSrc(AOS_DMA2_0, EVT_SRC_SPI3_SPTI);
    /* ADC2/SPI4 */
    AOS_SetTriggerEventSrc(AOS_DMA2_1, EVT_SRC_SPI4_SPRI);
    AOS_SetTriggerEventSrc(AOS_DMA2_2, EVT_SRC_SPI4_SPTI);

    /* ---- DMA channel init — identical layout for all 3 ADCs ---- */
    /* Indexes: (rx_dma, rx_ch, tx_dma, tx_ch, interrupt_on_rx_tc) */
    static const struct {
        CM_DMA_TypeDef *rx_dma;
        uint8_t         rx_ch;
        CM_DMA_TypeDef *tx_dma;
        uint8_t         tx_ch;
        bool            irq;
    } k_stream[CAPTURE_NUM_ADCS] = {
        { CM_DMA1, DMA_CH0, CM_DMA1, DMA_CH1, false },
        { CM_DMA1, DMA_CH2, CM_DMA2, DMA_CH0, false },
        { CM_DMA2, DMA_CH1, CM_DMA2, DMA_CH2, true  },  /* last ADC fires TC */
    };

    for (i = 0U; i < CAPTURE_NUM_ADCS; i++) {
        /* RX: SPI DR → buffer, 16-bit, src-fix, dest-inc */
        (void)DMA_StructInit(&dma_init);
        dma_init.u32IntEn       = k_stream[i].irq ? DMA_INT_ENABLE : DMA_INT_DISABLE;
        dma_init.u32SrcAddr     = (uint32_t)&g_dev[i]->spi->DR;
        dma_init.u32DestAddr    = (uint32_t)&g_buf[i][0U][0U];
        dma_init.u32DataWidth   = DMA_DATAWIDTH_16BIT;
        dma_init.u32BlockSize   = 1UL;
        dma_init.u32TransCount  = CAPTURE_FRAME_WORDS;
        dma_init.u32SrcAddrInc  = DMA_SRC_ADDR_FIX;
        dma_init.u32DestAddrInc = DMA_DEST_ADDR_INC;
        (void)DMA_Init(k_stream[i].rx_dma, k_stream[i].rx_ch, &dma_init);

        /* TX: dummy zero → SPI DR, 16-bit, src-fix, dest-fix */
        (void)DMA_StructInit(&dma_init);
        dma_init.u32IntEn       = DMA_INT_DISABLE;
        dma_init.u32SrcAddr     = (uint32_t)&g_tx_dummy;
        dma_init.u32DestAddr    = (uint32_t)&g_dev[i]->spi->DR;
        dma_init.u32DataWidth   = DMA_DATAWIDTH_16BIT;
        dma_init.u32BlockSize   = 1UL;
        dma_init.u32TransCount  = ADS131M08_TX_DMA_WORDS;
        dma_init.u32SrcAddrInc  = DMA_SRC_ADDR_FIX;
        dma_init.u32DestAddrInc = DMA_DEST_ADDR_FIX;
        (void)DMA_Init(k_stream[i].tx_dma, k_stream[i].tx_ch, &dma_init);

        if (k_stream[i].irq) {
            DMA_TransCompleteIntCmd(k_stream[i].rx_dma, DMA_INT_TC_CH1, ENABLE);
        }
    }

    g_write_idx = 0U;
    g_count     = 0U;
    g_target    = 0U;
    g_enabled   = false;
    g_busy      = false;
    g_armed     = false;
    g_done      = false;
}

void capture_start(uint32_t frames)
{
    uint8_t i;

    if ((frames == 0U) || (frames > CAPTURE_BUF_FRAMES)) {
        return;
    }

    g_write_idx = 0U;
    g_count     = 0U;
    g_target    = frames;
    g_enabled   = false;
    g_busy      = false;
    g_armed     = false;
    g_done      = false;

    dma_all_channels_cmd(false);

    for (i = 0U; i < CAPTURE_NUM_ADCS; i++) {
        gpio_set(g_dev[i]->cs_port, g_dev[i]->cs_pin);   /* CS high (deselect) */
        SPI_ClearStatus(g_dev[i]->spi,
                        SPI_FLAG_OVERRUN | SPI_FLAG_UNDERRUN |
                        SPI_FLAG_MD_FAULT | SPI_FLAG_PARITY_ERR);
    }
    EXTINT_ClearExtIntStatus(ADC_DRDY_EXTINT_CH);

    if (!arm_frame()) {
        return;
    }

    NVIC_ClearPendingIRQ(IRQ_DMA2_TC1);
    NVIC_ClearPendingIRQ(IRQ_DRDY);
    NVIC_EnableIRQ(IRQ_DMA2_TC1);
    NVIC_EnableIRQ(IRQ_DRDY);

    /* Assert CS on all three ADCs before first DRDY edge */
    for (i = 0U; i < CAPTURE_NUM_ADCS; i++) {
        gpio_clr(g_dev[i]->cs_port, g_dev[i]->cs_pin);
    }

    g_enabled = true;
}

void capture_stop(void)
{
    g_enabled = false;
    g_busy    = false;
    g_armed   = false;

    dma_all_channels_cmd(false);
    NVIC_ClearPendingIRQ(IRQ_DRDY);
    NVIC_DisableIRQ(IRQ_DRDY);
    EXTINT_ClearExtIntStatus(ADC_DRDY_EXTINT_CH);
}

bool capture_is_done(void)
{
    return g_done;
}

uint32_t capture_frame_count(void)
{
    return g_count;
}

bool capture_get_frame(uint32_t idx, uint8_t adc_idx, capture_frame_t *out)
{
    const uint16_t *raw;
    uint8_t ch;

    if ((out == NULL) || (adc_idx >= CAPTURE_NUM_ADCS) || (idx >= g_count)) {
        return false;
    }

    raw = &g_buf[adc_idx][idx][0U];
    out->status = raw[0U];
    for (ch = 0U; ch < ADS131M08_CHANNELS; ch++) {
        out->ch[ch] = (int32_t)(int16_t)raw[1U + ch];
    }
    out->crc = raw[CAPTURE_FRAME_WORDS - 1U];
    return true;
}

const uint16_t *capture_raw_frame(uint32_t idx, uint8_t adc_idx)
{
    if ((adc_idx >= CAPTURE_NUM_ADCS) || (idx >= CAPTURE_BUF_FRAMES)) {
        return NULL;
    }
    return &g_buf[adc_idx][idx][0U];
}

/* ============================================================
 * ISR entry points (registered in board_init.c)
 * Keep these as short as possible — they run at priority 15 / priority 4.
 * ============================================================ */

void capture_drdy_irq_handler(void)
{
    EXTINT_ClearExtIntStatus(ADC_DRDY_EXTINT_CH);

    if (g_enabled && g_armed && !g_busy) {
        g_armed = false;
        g_busy  = true;
        kick_frame();
    }
}

void capture_dma_done_irq_handler(void)
{
    frame_done();
}
