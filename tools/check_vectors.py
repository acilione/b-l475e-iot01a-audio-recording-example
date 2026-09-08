#!/usr/bin/env python3
"""Check the actual linked STM32L475 vectors, including the startup naming ABI."""
import argparse
from pathlib import Path
import struct
import subprocess


def check(elf, binary, nm):
    symbols = {}
    for line in subprocess.check_output([nm, str(elf)], text=True).splitlines():
        fields = line.split()
        if len(fields) == 3:
            address, kind, name = fields
            symbols[name] = (int(address, 16), kind)
    image = Path(binary).read_bytes()
    default = symbols['Default_Handler'][0] | 1
    # Vector slots = 16 + IRQn; SysTick_IRQn = -1 (CMSIS stm32l475xx.h).
    for slot, name in ((15, 'SysTick_Handler'), (30, 'DMA1_CH4_IRQHandler'),
                       (77, 'DFSDM1_FLT0_IRQHandler')):
        address, kind = symbols.get(name, (0, '?'))
        vector = struct.unpack_from('<I', image, slot * 4)[0]
        if kind != 'T' or vector != (address | 1) or vector == default:
            raise RuntimeError(f'{name}: vector {slot} does not point to a strong '
                               f'application handler (symbol={kind}, vector=0x{vector:08x})')
    print('Linked SysTick, DMA and DFSDM interrupt vectors: PASS')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('elf', type=Path)
    parser.add_argument('binary', type=Path)
    parser.add_argument('--nm', default='arm-none-eabi-nm')
    args = parser.parse_args()
    check(args.elf, args.binary, args.nm)
