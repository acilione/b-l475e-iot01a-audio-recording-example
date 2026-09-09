#include "audio.h"
#include "board.h"
#include "audio_dsp.h"
static DFSDM_Channel_HandleTypeDef channel;
static DFSDM_Filter_HandleTypeDef filter;
static DMA_HandleTypeDef dma;
static int32_t raw[2 * AUDIO_BLOCK_SAMPLES];
static int16_t queue[AUDIO_QUEUE_BLOCKS][AUDIO_BLOCK_SAMPLES];
/* ISR produces, main consumes. Publish only complete blocks. */
static volatile uint32_t head, tail, error;
static volatile bool accepting, stop_requested;
static uint32_t warmup;
void audio_init(void)
{
    __HAL_RCC_GPIOE_CLK_ENABLE();
    __HAL_RCC_DMA1_CLK_ENABLE();
    __HAL_RCC_DFSDM1_CLK_ENABLE();
    RCC_PeriphCLKInitTypeDef clock = {0};
    clock.PeriphClockSelection = RCC_PERIPHCLK_DFSDM1;
    clock.Dfsdm1ClockSelection = RCC_DFSDM1CLKSOURCE_PCLK2;
    if (HAL_RCCEx_PeriphCLKConfig(&clock) != HAL_OK) board_fatal();
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin = GPIO_PIN_7 | GPIO_PIN_9;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF6_DFSDM1;
    HAL_GPIO_Init(GPIOE, &gpio);
    channel.Instance = DFSDM1_Channel2;
    channel.Init.OutputClock.Activation = ENABLE;
    channel.Init.OutputClock.Selection = DFSDM_CHANNEL_OUTPUT_CLOCK_SYSTEM;
    channel.Init.OutputClock.Divider = AUDIO_CLOCK_DIVIDER;
    channel.Init.Input.Multiplexer = DFSDM_CHANNEL_EXTERNAL_INPUTS;
    channel.Init.Input.DataPacking = DFSDM_CHANNEL_STANDARD_MODE;
    channel.Init.Input.Pins = DFSDM_CHANNEL_SAME_CHANNEL_PINS;
    channel.Init.SerialInterface.Type = DFSDM_CHANNEL_SPI_RISING;
    channel.Init.SerialInterface.SpiClock = DFSDM_CHANNEL_SPI_CLOCK_INTERNAL;
    channel.Init.Awd.FilterOrder = DFSDM_CHANNEL_FASTSINC_ORDER;
    channel.Init.Awd.Oversampling = 1;
    channel.Init.Offset = 0;
    channel.Init.RightBitShift = 0;
    if (HAL_DFSDM_ChannelInit(&channel) != HAL_OK) board_fatal();
    /* RM0351: DMA1 channel 4, request 0 = DFSDM1_FLT0. */
    dma.Instance = DMA1_Channel4;
    dma.Init.Request = DMA_REQUEST_0;
    dma.Init.Direction = DMA_PERIPH_TO_MEMORY;
    dma.Init.PeriphInc = DMA_PINC_DISABLE;
    dma.Init.MemInc = DMA_MINC_ENABLE;
    dma.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
    dma.Init.MemDataAlignment = DMA_MDATAALIGN_WORD;
    dma.Init.Mode = DMA_CIRCULAR;
    dma.Init.Priority = DMA_PRIORITY_HIGH;
    if (HAL_DMA_Init(&dma) != HAL_OK) board_fatal();
    __HAL_LINKDMA(&filter, hdmaReg, dma);
    filter.Instance = DFSDM1_Filter0;
    filter.Init.RegularParam.Trigger = DFSDM_FILTER_SW_TRIGGER;
    filter.Init.RegularParam.FastMode = ENABLE;
    filter.Init.RegularParam.DmaMode = ENABLE;
    filter.Init.InjectedParam.Trigger = DFSDM_FILTER_SW_TRIGGER;
    filter.Init.InjectedParam.ScanMode = DISABLE;
    filter.Init.InjectedParam.DmaMode = DISABLE;
    filter.Init.InjectedParam.ExtTrigger = DFSDM_FILTER_EXT_TRIG_TIM1_TRGO;
    filter.Init.InjectedParam.ExtTriggerEdge = DFSDM_FILTER_EXT_TRIG_RISING_EDGE;
    filter.Init.FilterParam.SincOrder = DFSDM_FILTER_SINC3_ORDER;
    filter.Init.FilterParam.Oversampling = AUDIO_OVERSAMPLING;
    filter.Init.FilterParam.IntOversampling = 1;
    if (HAL_DFSDM_FilterInit(&filter) != HAL_OK ||
        HAL_DFSDM_FilterConfigRegChannel(&filter, DFSDM_CHANNEL_2,
                                         DFSDM_CONTINUOUS_CONV_ON) != HAL_OK)
        board_fatal();
    HAL_NVIC_SetPriority(DMA1_Channel4_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(DMA1_Channel4_IRQn);
    HAL_NVIC_SetPriority(DFSDM1_FLT0_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(DFSDM1_FLT0_IRQn);
}
bool audio_start(void)
{
    head = tail = error = 0;
    stop_requested = false;
    warmup = (AUDIO_RATE + 10U * AUDIO_BLOCK_SAMPLES - 1U) /
             (10U * AUDIO_BLOCK_SAMPLES); /* Discard at least 100 ms. */
    audio_dsp_reset();
    accepting = true;
    /* HAL's DMA start does not enable the peripheral overrun interrupt. */
    filter.Instance->FLTICR = DFSDM_FLTICR_CLRROVRF;
    filter.Instance->FLTCR2 |= DFSDM_FLTCR2_ROVRIE;
    if (HAL_DFSDM_FilterRegularStart_DMA(&filter, raw, 2 * AUDIO_BLOCK_SAMPLES) != HAL_OK) {
        error = AUDIO_DMA_ERROR;
        accepting = false;
        return false;
    }
    return true;
}
void audio_request_stop(void) { stop_requested = true; }
void audio_stop(void)
{
    accepting = false;
    filter.Instance->FLTCR2 &= ~DFSDM_FLTCR2_ROVRIE;
    HAL_DFSDM_FilterRegularStop_DMA(&filter);
}
bool audio_finished(void) { return !accepting; }
uint32_t audio_error(void) { return error; }
const int16_t *audio_peek(void)
{
    if (head == tail) return NULL;
    __DMB();
    return queue[tail % AUDIO_QUEUE_BLOCKS];
}
void audio_release(void) { __DMB(); ++tail; }
static void captured(const int32_t *samples)
{
    if (!accepting) return;
    if (head - tail >= AUDIO_QUEUE_BLOCKS) {
        error = AUDIO_OVERFLOW;
        accepting = false;
        return;
    }
    int16_t *pcm = queue[head % AUDIO_QUEUE_BLOCKS];
    for (uint32_t i = 0; i < AUDIO_BLOCK_SAMPLES; ++i) {
        pcm[i] = audio_dsp_sample(samples[i]);
    }
    if (warmup) --warmup;
    else { __DMB(); ++head; }
    if (stop_requested) accepting = false;
}
void HAL_DFSDM_FilterRegConvHalfCpltCallback(DFSDM_Filter_HandleTypeDef *h)
{
    if (h == &filter) captured(raw);
}
void HAL_DFSDM_FilterRegConvCpltCallback(DFSDM_Filter_HandleTypeDef *h)
{
    if (h == &filter) captured(raw + AUDIO_BLOCK_SAMPLES);
}
void HAL_DFSDM_FilterErrorCallback(DFSDM_Filter_HandleTypeDef *h)
{
    if (h == &filter) { error = AUDIO_DMA_ERROR; accepting = false; }
}
/* Match this project's startup_stm32l475xx.S spelling, not HAL's IRQ enum. */
void DMA1_CH4_IRQHandler(void)
{
    /* Both halves pending means DMA buffer ownership was lost. */
    uint32_t flags = DMA1->ISR;
    if ((flags & (DMA_ISR_HTIF4 | DMA_ISR_TCIF4)) == (DMA_ISR_HTIF4 | DMA_ISR_TCIF4)) {
        error = AUDIO_OVERFLOW;
        accepting = false;
    }
    HAL_DMA_IRQHandler(&dma);
}
void DFSDM1_FLT0_IRQHandler(void) { HAL_DFSDM_IRQHandler(&filter); }
