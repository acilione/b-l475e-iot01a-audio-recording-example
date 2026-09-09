#pragma once

#ifndef AUDIO_RATE
#define AUDIO_RATE 16000U
#endif
#ifndef AUDIO_GAIN
#define AUDIO_GAIN 1
#endif
#ifndef AUDIO_HIGHPASS_HZ
#define AUDIO_HIGHPASS_HZ 10
#endif

/* Keep PDM within the MP34DT01's 1-3.25 MHz clock range. */
#if AUDIO_RATE == 16000
#define AUDIO_CLOCK_DIVIDER 24U
#define AUDIO_OVERSAMPLING 125U
#elif AUDIO_RATE == 24000
#define AUDIO_CLOCK_DIVIDER 16U
#define AUDIO_OVERSAMPLING 125U
#elif AUDIO_RATE == 32000
#define AUDIO_CLOCK_DIVIDER 15U
#define AUDIO_OVERSAMPLING 100U
#else
#error "Supported sample rates: 16000, 24000, 32000"
#endif

#if AUDIO_GAIN < 1 || AUDIO_GAIN > 32
#error "AUDIO_GAIN must be an integer from 1 to 32"
#endif
#if AUDIO_HIGHPASS_HZ < 0 || AUDIO_HIGHPASS_HZ > 200
#error "AUDIO_HIGHPASS_HZ must be an integer from 0 to 200"
#endif
