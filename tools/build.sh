#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
usage() {
    echo 'Usage: tools/build.sh [Debug|Release|Baseline|Wideband|Boost|HighGain] [options]'
    echo '  --rate HZ       16000, 24000 or 32000; overrides the profile sample rate'
    echo '  --gain N        Integer amplitude multiplier 1-32 (not dB)'
    echo '  --highpass HZ   Integer cutoff 0-200; 0 disables DC removal'
    echo '  --flash         Build, then program the connected board'
    echo 'Example: tools/build.sh Boost --rate 24000 --gain 6 --highpass 40 --flash'
    echo 'Omitted values use profile defaults; overrides apply only to this invocation.'
}
if [[ "${1:-}" == --help || "${1:-}" == -h ]]; then usage; exit 0; fi
preset="${1:-Debug}"
if (($#)); then shift; fi
case "$preset" in Debug|Release|Baseline|Wideband|Boost|HighGain) ;;
    *) usage >&2; exit 2;; esac
flash=false
overrides=()
case "$preset" in Debug|Release)
    overrides=(-DAUDIO_RATE=16000 -DAUDIO_GAIN=1 -DAUDIO_HIGHPASS_HZ=10);;
esac
while (($#)); do
    case "$1" in
        --flash) flash=true; shift;;
        --rate|--gain|--highpass)
            if (($# < 2)) || [[ ! "$2" =~ ^(0|[1-9][0-9]*)$ ]]; then
                echo "$1 requires an integer value" >&2; exit 2
            fi
            case "$1" in
                --rate) overrides+=("-DAUDIO_RATE=$2");;
                --gain) overrides+=("-DAUDIO_GAIN=$2");;
                --highpass) overrides+=("-DAUDIO_HIGHPASS_HZ=$2");;
            esac
            shift 2;;
        --help|-h) usage; exit 0;;
        *) echo "Unknown option: $1" >&2; usage >&2; exit 2;;
    esac
done
# Use tools already installed by STM32Cube for VS Code, if not on PATH.
shopt -s nullglob
for bundle in gnu-tools-for-stm32 cmake ninja programmer; do
    candidates=("${XDG_DATA_HOME:-$HOME/.local/share}/stm32cube/bundles/$bundle"/*/bin)
    if ((${#candidates[@]})); then export PATH="${candidates[-1]}:$PATH"; fi
done
echo "Profile: $preset (effective audio parameters follow)"
cmake --preset "$preset" "${overrides[@]}"
cmake --build --preset "$preset"
if $flash; then
    STM32_Programmer_CLI -c port=SWD -w "build/$preset/microphone_prototype_1.elf" -v -rst
fi
