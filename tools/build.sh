#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
# Use tools already installed by STM32Cube for VS Code, if not on PATH.
shopt -s nullglob
for bundle in gnu-tools-for-stm32 cmake ninja programmer; do
    candidates=("${XDG_DATA_HOME:-$HOME/.local/share}/stm32cube/bundles/$bundle"/*/bin)
    if ((${#candidates[@]})); then export PATH="${candidates[-1]}:$PATH"; fi
done
preset="${1:-Debug}"
case "$preset" in Debug|Release) ;; *) echo 'Usage: tools/build.sh [Debug|Release] [--flash]' >&2; exit 2;; esac
cmake --preset "$preset"
cmake --build --preset "$preset"
if [[ "${2:-}" == --flash ]]; then
    STM32_Programmer_CLI -c port=SWD -w "build/$preset/microphone_prototype_1.elf" -v -rst
fi
