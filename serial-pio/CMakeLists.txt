set(PRJ_NAME "serial-pio")

add_executable(${PRJ_NAME} 
    src/main.c
)

target_link_libraries(${PRJ_NAME} 
    PUBLIC 
        pico_stdlib
        # hardware_uart
        # hardware_dma
        # hardware_irq
)

# stdio -> USB --------------------------------------------------------
pico_enable_stdio_usb(${PRJ_NAME} 1)
pico_enable_stdio_uart(${PRJ_NAME} 0)

# PIO state machine ---------------------------------------------------
# pico_generate_pio_header(${PROJECT_NAME}
#     ${CMAKE_SOURCE_DIR}/src/blink.pio
#     # OUTPUT_DIR ${CMAKE_SOURCE_DIR}
# )

# pico_generate_pio_header(${PROJECT_NAME}
#     ${CMAKE_SOURCE_DIR}/src/pwm_pwm.pio
#     # OUTPUT_DIR ${CMAKE_SOURCE_DIR}
# )

# create uf2 output --------------------------------------------------
pico_add_extra_outputs(${PRJ_NAME})

# fix cleanup command ------------------------------------------------
set(clean_files
    ${PRJ_NAME}.bin
    ${PRJ_NAME}.hex
    ${PRJ_NAME}.elf
    ${PRJ_NAME}.dis
    ${PRJ_NAME}.elf.map
    ${PRJ_NAME}.uf2)

set_target_properties(${PRJ_NAME}
    PROPERTIES
        ADDITIONAL_CLEAN_FILES
            "${clean_files}")

# Show info after project bulid ---------------------------------------
add_custom_command(
    TARGET ${PRJ_NAME}
    POST_BUILD
    COMMAND echo -------------------------------------
            # && ls -al ${PROJECT_NAME}.uf2
            # && stat -f "%N %z / 2097152B of Flash" ${PROJECT_NAME}.uf2
            # && echo -------------------------------------
            && picotool info ${PRJ_NAME}.uf2 -a
            && echo -------------------------------------
)
