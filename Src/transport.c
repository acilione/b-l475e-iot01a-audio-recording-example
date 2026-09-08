#include "transport.h"
#include "board.h"
#include "audio.h"
#include <string.h>
static uint32_t sequence, last_heartbeat;
static bool seen_host;
void transport_poll(void)
{
    /* Host sends just one byte every 500 ms. */
    if (__HAL_UART_GET_FLAG(&huart1, UART_FLAG_ORE))
        __HAL_UART_CLEAR_OREFLAG(&huart1);
    if (__HAL_UART_GET_FLAG(&huart1, UART_FLAG_RXNE)) {
        uint8_t c = (uint8_t)huart1.Instance->RDR;
        if (c == 'H') { last_heartbeat = HAL_GetTick(); seen_host = true; }
    }
}
bool transport_ready(void)
{
    return seen_host && (uint32_t)(HAL_GetTick() - last_heartbeat) < 2000U;
}
void transport_new_recording(void) { sequence = 0; }
static uint32_t crc_update(uint32_t crc, const uint8_t *data, uint32_t n)
{
    while (n--) {
        crc ^= *data++;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (0xedb88320U & (0U - (crc & 1U)));
    }
    return crc;
}
bool transport_send(uint32_t kind, const void *payload, uint32_t length)
{
    /* Little-endian: magic, kind, sequence, length, CRC32, payload.
       CRC covers the first 16 header bytes followed by the payload. */
    uint32_t frame[5 + AUDIO_BLOCK_SAMPLES / 2];
    if (length > AUDIO_BLOCK_SAMPLES * 2U) return false;
    frame[0] = 0x3143494dU; /* MIC1 */
    frame[1] = kind;
    frame[2] = sequence++;
    frame[3] = length;
    memcpy(&frame[5], payload, length);
    uint32_t crc = crc_update(0xffffffffU, (uint8_t *)frame, 16);
    frame[4] = ~crc_update(crc, payload, length);
    /* 340 bytes = 3.4 ms at 1 Mbaud. Capture DMA runs during this bounded wait. */
    return HAL_UART_Transmit(&huart1, (uint8_t *)frame, (uint16_t)(20 + length), 20) == HAL_OK;
}
