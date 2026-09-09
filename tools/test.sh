#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/host
cc -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -IInc \
   tests/test_button.c Src/button.c -o build/host/test_button
build/host/test_button
for rate in 16000 24000 32000; do
    for settings in '1 0' '1 10' '4 60' '8 60'; do
        read -r gain highpass <<< "$settings"
        cc -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -IInc \
           -DAUDIO_RATE="$rate" -DAUDIO_GAIN="$gain" -DAUDIO_HIGHPASS_HZ="$highpass" \
           tests/test_audio_dsp.c Src/audio_dsp.c -lm -o build/host/test_audio_dsp
        build/host/test_audio_dsp
    done
done
python3 -m unittest discover -s tests -v
