# Third-party notices

The root MIT license covers original application code, host tools, tests, and documentation. It does not replace third-party terms.

- `Drivers/STM32L4xx_HAL_Driver/`: STMicroelectronics HAL, with its [license](Drivers/STM32L4xx_HAL_Driver/LICENSE.md).
- `Drivers/CMSIS/Device/ST/STM32L4xx/`: STMicroelectronics CMSIS device support, with its [license](Drivers/CMSIS/Device/ST/STM32L4xx/LICENSE.md).
- `Drivers/CMSIS/Include/`: Arm CMSIS Core headers, with the [Apache-2.0 license](Drivers/CMSIS/LICENSE.txt) and individual file notices.
- `Inc/stm32l4xx_hal_conf.h`: adapted from ST's HAL configuration template; retains its ST copyright notice and follows the HAL license above.
- `Src/startup_stm32l475xx.S`, `Src/syscall.c`, `Src/sysmem.c`, `stm32l475xg_flash.ld`, and generated build/project metadata originate from STM32Cube tooling. Their original notices are retained. The application license does not relicense these generated third-party portions.

Pinned versions, source links, and archive checksums are listed in [Drivers/README.md](Drivers/README.md).
