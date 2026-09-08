#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/host
cc -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -IInc \
   tests/test_button.c Src/button.c -o build/host/test_button
build/host/test_button
python3 -m unittest discover -s tests -v
