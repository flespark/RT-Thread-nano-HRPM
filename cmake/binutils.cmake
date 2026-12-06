# Helper macro to generate .hex, .bin, .asm and print memory size for firmware targets.
function(rt_generate_extra_output TARGET_NAME)
    set(ELF_FILE $<TARGET_FILE:${TARGET_NAME}>)
    set(HEX_FILE ${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}.hex)
    set(BIN_FILE ${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}.bin)

    add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -O ihex ${ELF_FILE} ${HEX_FILE}
        COMMAND ${CMAKE_OBJCOPY} -O binary ${ELF_FILE} ${BIN_FILE}
        COMMAND ${CMAKE_SIZE} --format=berkeley ${ELF_FILE}
        COMMENT "Generating ${TARGET_NAME}.hex / ${TARGET_NAME}.bin and printing size"
        VERBATIM
    )
endfunction()
