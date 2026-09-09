#pragma once
#include <stdint.h>

void audio_dsp_reset(void);
int16_t audio_dsp_sample(int32_t dfsdm_word);
