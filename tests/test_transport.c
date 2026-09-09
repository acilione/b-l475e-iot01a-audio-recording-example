#include "board.h"
#include "transport.h"
#include "audio.h"
#include <stdio.h>
UART_HandleTypeDef huart1;
uint32_t HAL_GetTick(void) { return 0; }
int HAL_UART_Transmit(UART_HandleTypeDef *h, uint8_t *data, uint16_t n, uint32_t timeout)
{
    (void)h; (void)timeout;
    return fwrite(data, 1, n, stdout) == n ? HAL_OK : 1;
}
int main(void)
{
    uint32_t format[] = {AUDIO_RATE, 1, 16, 160};
    int16_t pcm[160];
    for (int i = 0; i < 160; ++i) pcm[i] = (int16_t)(i - 80);
    uint32_t end[] = {160, 0};
    transport_new_recording();
    return !(transport_send(PACKET_START, format, sizeof format) &&
             transport_send(PACKET_AUDIO, pcm, sizeof pcm) &&
             transport_send(PACKET_END, end, sizeof end));
}
