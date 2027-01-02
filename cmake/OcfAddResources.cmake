# ==================================================================================================
#  ocf_add_resources
# ==================================================================================================
# Embeds files into a target with respack (see tools/respack/resource-pack-design.md):
#
#   ocf_add_resources(<target> NAME <name> FILES <file>...)
#
# The target can then include <name>.h. The files can be outputs of add_custom_command() in the same
# directory. Linux needs the ASM language and the other platforms C, enabled by the caller because
# enable_language() does not work in a function.
function(ocf_add_resources TARGET_NAME)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "NAME" "FILES")
    if (NOT ARG_NAME OR NOT ARG_FILES)
        message(FATAL_ERROR "ocf_add_resources: NAME and FILES are required")
    endif()

    set(OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/resources")
    set(HEADER_FILE "${OUTPUT_DIR}/${ARG_NAME}.h")

    if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set(FORMAT asm)
        set(SOURCE_FILE "${OUTPUT_DIR}/${ARG_NAME}.S")
        set(BINARY_FILE "${OUTPUT_DIR}/${ARG_NAME}.bin")
        # The compiler does not report files read by .incbin as dependencies
        set_source_files_properties("${SOURCE_FILE}" PROPERTIES OBJECT_DEPENDS "${BINARY_FILE}")
    else()
        set(FORMAT c)
        set(SOURCE_FILE "${OUTPUT_DIR}/${ARG_NAME}.c")
        set(BINARY_FILE)
    endif()

    add_custom_command(
        OUTPUT "${HEADER_FILE}" "${SOURCE_FILE}" ${BINARY_FILE}
        COMMAND respack -n "${ARG_NAME}" -o "${OUTPUT_DIR}" --format ${FORMAT} ${ARG_FILES}
        DEPENDS respack ${ARG_FILES}
        COMMENT "Packing resources: ${ARG_NAME}"
        VERBATIM
    )

    target_sources(${TARGET_NAME} PRIVATE "${HEADER_FILE}" "${SOURCE_FILE}")
    # Also where the assembler looks for the .bin
    target_include_directories(${TARGET_NAME} PRIVATE "${OUTPUT_DIR}")
endfunction()
