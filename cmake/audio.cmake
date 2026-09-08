# Application-owned file; Cube Project Manager's managed files stay untouched.
set(HAL_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32L4xx_HAL_Driver)
set(CMSIS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS)
target_sources(${PROJECT_NAME} PRIVATE
    Src/board.c Src/button.c Src/audio.c Src/transport.c Src/recorder.c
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
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_vectors.py
            $<TARGET_FILE:${PROJECT_NAME}>
            ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.bin --nm ${CMAKE_NM}
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${PROJECT_NAME}>
    VERBATIM)
