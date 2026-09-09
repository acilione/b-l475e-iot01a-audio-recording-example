#include "audio_dsp.h"
#include "audio_config.h"

static float dc;

void audio_dsp_reset(void) { dc = 0.0f; }

int16_t audio_dsp_sample(int32_t dfsdm_word)
{
    /* Normalize Sinc3 gain before applying user gain. Retain the original
       16 kHz full-scale mapping (125^3 / 64 = 30517.578 PCM units). */
    const float scale = 30517.578125f /
        (AUDIO_OVERSAMPLING * AUDIO_OVERSAMPLING * AUDIO_OVERSAMPLING);
    const float omega = 6.28318530718f * AUDIO_HIGHPASS_HZ;
    const float alpha = omega / (AUDIO_RATE + omega);
    float x = (float)(dfsdm_word >> 8) * scale;
    dc += alpha * (x - dc);
    x = (x - dc) * AUDIO_GAIN;
    if (x > INT16_MAX) return INT16_MAX;
    if (x < INT16_MIN) return INT16_MIN;
    return (int16_t)x;
}
