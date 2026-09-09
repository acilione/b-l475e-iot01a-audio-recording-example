# Application-owned file; Cube Project Manager's managed files stay untouched.
set(AUDIO_RATE "16000" CACHE STRING "PCM sample rate: 16000, 24000 or 32000 Hz")
set(AUDIO_GAIN "1" CACHE STRING "Digital amplitude multiplier: integer 1-32")
set(AUDIO_HIGHPASS_HZ "10" CACHE STRING "Rumble/DC filter cutoff: integer 0-200 Hz")
if(NOT AUDIO_RATE MATCHES "^(16000|24000|32000)$")
    message(FATAL_ERROR "AUDIO_RATE must be 16000, 24000 or 32000")
endif()
foreach(setting AUDIO_GAIN AUDIO_HIGHPASS_HZ)
    if(NOT "${${setting}}" MATCHES "^(0|[1-9][0-9]*)$")
        message(FATAL_ERROR "${setting} must be an integer")
    endif()
endforeach()
if(AUDIO_GAIN LESS 1 OR AUDIO_GAIN GREATER 32 OR AUDIO_HIGHPASS_HZ GREATER 200)
    message(FATAL_ERROR "AUDIO_GAIN range: 1-32; AUDIO_HIGHPASS_HZ range: 0-200")
endif()
target_compile_definitions(${PROJECT_NAME} PRIVATE
    AUDIO_RATE=${AUDIO_RATE} AUDIO_GAIN=${AUDIO_GAIN} AUDIO_HIGHPASS_HZ=${AUDIO_HIGHPASS_HZ})
message(STATUS "Effective audio settings: sample rate ${AUDIO_RATE} Hz; digital gain ${AUDIO_GAIN}x (amplitude, not dB); high-pass cutoff ${AUDIO_HIGHPASS_HZ} Hz (0 = disabled); mono PCM16")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/audio-settings.json" CONTENT
    "{\n  \"sample_rate_hz\": ${AUDIO_RATE},\n  \"gain_multiplier\": ${AUDIO_GAIN},\n  \"highpass_hz\": ${AUDIO_HIGHPASS_HZ},\n  \"channels\": 1,\n  \"bits_per_sample\": 16\n}\n")
set(HAL_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32L4xx_HAL_Driver)
set(CMSIS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS)
target_sources(${PROJECT_NAME} PRIVATE
    Src/board.c Src/button.c Src/audio.c Src/audio_dsp.c Src/transport.c Src/recorder.c
    ${CMSIS_DIR}/Device/ST/STM32L4xx/Source/Templates/system_stm32l4xx.c
)
foreach(module hal hal_cortex hal_dma hal_dfsdm hal_flash hal_flash_ex hal_gpio
               hal_pwr hal_pwr_ex hal_rcc hal_rcc_ex hal_uart hal_uart_ex)
    target_sources(${PROJECT_NAME} PRIVATE ${HAL_DIR}/Src/stm32l4xx_${module}.c)
endforeach()
target_include_directories(${PROJECT_NAME} PRIVATE
    ${HAL_DIR}/Inc ${CMSIS_DIR}/Include ${CMSIS_DIR}/Device/ST/STM32L4xx/Include)
target_compile_definitions(${PROJECT_NAME} PRIVATE USE_HAL_DRIVER STM32L475xx)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set_property(TARGET ${PROJECT_NAME} APPEND PROPERTY LINK_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_vectors.py)
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${PROJECT_NAME}>
            ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.bin
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${PROJECT_NAME}>
            ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.hex
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_vectors.py
            $<TARGET_FILE:${PROJECT_NAME}>
            ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.bin --nm ${CMAKE_NM}
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${PROJECT_NAME}>
    VERBATIM)
