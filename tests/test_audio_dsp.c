#include "audio_config.h"
#include "audio_dsp.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static int32_t raw_sample(float fraction)
{
    int32_t value = (int32_t)(fraction *
        (AUDIO_OVERSAMPLING * AUDIO_OVERSAMPLING * AUDIO_OVERSAMPLING));
    return value * 256;
}

static float tone_rms(float frequency)
{
    audio_dsp_reset();
    double energy = 0;
    for (unsigned i = 0; i < AUDIO_RATE; ++i) {
        float input = 0.01f * sinf(6.28318530718f * frequency * i / AUDIO_RATE);
        int16_t sample = audio_dsp_sample(raw_sample(input));
        if (i >= AUDIO_RATE / 2) energy += (double)sample * sample;
    }
    return (float)sqrt(energy / (AUDIO_RATE / 2));
}

int main(void)
{
    assert(48000000U / AUDIO_CLOCK_DIVIDER / AUDIO_OVERSAMPLING == AUDIO_RATE);
    float rms = tone_rms(1000);
    float expected = 0.01f * 30517.578125f * AUDIO_GAIN / sqrtf(2);
    assert(rms > expected * 0.95f && rms < expected * 1.01f);
    if (AUDIO_HIGHPASS_HZ >= 60) assert(tone_rms(30) < rms * 0.5f);
    audio_dsp_reset();
    int16_t sample = 0;
    for (unsigned i = 0; i < AUDIO_RATE; ++i)
        sample = audio_dsp_sample(raw_sample(0.1f));
    if (AUDIO_HIGHPASS_HZ > 0) assert(sample >= -2 && sample <= 2);
    if (AUDIO_GAIN >= 4) {
        audio_dsp_reset();
        assert(audio_dsp_sample(raw_sample(1.0f)) == INT16_MAX);
        audio_dsp_reset();
        assert(audio_dsp_sample(raw_sample(-1.0f)) == INT16_MIN);
    }
    audio_dsp_reset();
    assert(audio_dsp_sample(0) == 0);
    puts("DSP rate, level, high-pass, clipping and reset: PASS");
}
