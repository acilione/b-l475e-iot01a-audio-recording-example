#pragma once
#include <stdbool.h>
#include <stdint.h>
#define AUDIO_RATE 16000U
#define AUDIO_BLOCK_SAMPLES 160U
#define AUDIO_QUEUE_BLOCKS 32U
enum { AUDIO_OK = 0, AUDIO_OVERFLOW = 1, AUDIO_DMA_ERROR = 2,
       AUDIO_HOST_LOST = 3, AUDIO_TRANSPORT_ERROR = 4, AUDIO_STALLED = 5 };
void audio_init(void);
bool audio_start(void);
void audio_request_stop(void);
void audio_stop(void);
bool audio_finished(void);
const int16_t *audio_peek(void);
void audio_release(void);
uint32_t audio_error(void);
