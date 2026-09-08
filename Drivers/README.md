# Vendored dependencies

Selected upstream files, with their license notices retained. No build-time downloads are needed. Application configuration is in `Inc/stm32l4xx_hal_conf.h`.

| Component | Release | Source | License |
| --- | --- | --- | --- |
| STM32L4 HAL | v1.13.5 | https://github.com/STMicroelectronics/stm32l4xx-hal-driver/tree/v1.13.5 | `STM32L4xx_HAL_Driver/LICENSE.md` |
| STM32L4 CMSIS device | v1.7.5 | https://github.com/STMicroelectronics/cmsis-device-l4/tree/v1.7.5 | `CMSIS/Device/ST/STM32L4xx/LICENSE.md` |
| ARM CMSIS Core | 5.9.0 | https://github.com/ARM-software/CMSIS_5/tree/5.9.0 | `CMSIS/LICENSE.txt` |

Downloaded codeload release archive SHA-256 checksums:

```
219d749bf866c4d0d5e2c3a125f231c751a283130354bd8f8c6a8e18ca1673ab  stm32l4xx-hal-driver-v1.13.5.tar.gz
cc98c0cd067a08df6b827e92613167ac8bd847764603bb4bc77bc96103a11946  cmsis-device-l4-v1.7.5.tar.gz
9ce693dd15c41f02506adda79323c077912b3211303ca0d9b28b8ebe735a7031  CMSIS_5-5.9.0.tar.gz
```

Only the needed HAL C sources, STM32L475 device headers/system source, and CMSIS Core headers are included. Upstream HAL headers are kept together for their conditional dependencies. The supplied project startup assembly and linker script are retained.
