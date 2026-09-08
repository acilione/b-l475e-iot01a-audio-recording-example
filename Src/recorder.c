#include "recorder.h"
#include "audio.h"
#include "board.h"
#include "button.h"
#include "transport.h"
static Button button;
static bool recording, stopping;
static uint32_t samples_sent, reason, last_block_at, error_until;
void recorder_init(void)
{
    audio_init();
    button_init(&button, board_button_pressed(), HAL_GetTick());
}
void recorder_poll(void)
{
    transport_poll();
    uint32_t now = HAL_GetTick();
    bool event = button_poll(&button, board_button_pressed(), now, recording ? 1000U : 2000U);
    if (!recording) {
        if (event) {
            if (!transport_ready()) error_until = now + 2000U;
            else {
                uint32_t format[] = {AUDIO_RATE, 1, 16, AUDIO_BLOCK_SAMPLES};
                transport_new_recording();
                if (transport_send(PACKET_START, format, sizeof format)) {
                    samples_sent = reason = 0;
                    stopping = false;
                    recording = true;
                    last_block_at = now;
                    if (!audio_start()) reason = AUDIO_DMA_ERROR;
                } else error_until = now + 2000U;
            }
        }
    } else {
        if (event && !stopping) { stopping = true; audio_request_stop(); }
        if (!transport_ready()) reason = AUDIO_HOST_LOST;
        if (audio_error()) reason = audio_error();
        if ((uint32_t)(now - last_block_at) > 1000U && !audio_finished()) reason = AUDIO_STALLED;
        if (reason) audio_stop();
        const int16_t *pcm = audio_peek();
        if (pcm) {
            if (transport_send(PACKET_AUDIO, pcm, AUDIO_BLOCK_SAMPLES * 2U))
                samples_sent += AUDIO_BLOCK_SAMPLES;
            else { reason = AUDIO_TRANSPORT_ERROR; audio_stop(); }
            audio_release();
            last_block_at = now;
        }
        if (audio_finished() && !audio_peek()) {
            audio_stop();
            uint32_t end[] = {samples_sent, reason};
            if (!transport_send(PACKET_END, end, sizeof end)) reason = AUDIO_TRANSPORT_ERROR;
            recording = false;
            if (reason) error_until = now + 2000U;
        }
    }
    bool error_flash = (int32_t)(error_until - now) > 0;
    board_led(error_flash ? ((now / 100U) % 2U) :
              recording || (!transport_ready() && (now % 1000U < 100U)));
}
