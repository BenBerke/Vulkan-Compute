cmake_minimum_required(VERSION 4.4)
project(Noita)

set(CMAKE_CXX_STANDARD 20)

find_package(Vulkan REQUIRED)
find_package(SDL3 REQUIRED)

add_executable(Noita src/main.cpp
        src/Renderer.cpp
        Headers/Renderer.hpp
        Headers/Objects/GpuItem.hpp
)

set(SLANG_ROOT "C:/libs/slang" CACHE PATH "Slang installation")
find_program(
        SLANGC_EXECUTABLE
        NAMES slangc slangc.exe
        HINTS "${SLANG_ROOT}/bin"
        REQUIRED
)

set(SLANG_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Shaders")
set(SLANG_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/Shaders")

function(add_slang_shader TARGET OUTPUT_NAME SOURCE ENTRY STAGE)
    set(OUTPUT_FILE "${SLANG_OUTPUT_DIR}/${OUTPUT_NAME}.spv")

    add_custom_command(
            OUTPUT "${OUTPUT_FILE}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${SLANG_OUTPUT_DIR}"
            COMMAND "${SLANGC_EXECUTABLE}"
            "${SLANG_SOURCE_DIR}/${SOURCE}"
            -entry "${ENTRY}"
            -stage "${STAGE}"
            -target spirv
            -profile spirv_1_6
            -O3
            -o "${OUTPUT_FILE}"
            DEPENDS
            "${SLANG_SOURCE_DIR}/${SOURCE}"
            "${SLANG_SOURCE_DIR}/GpuItem.slang"
            VERBATIM
    )

    add_custom_target(
            "${TARGET}_${OUTPUT_NAME}"
            DEPENDS "${OUTPUT_FILE}"
    )

    add_dependencies("${TARGET}" "${TARGET}_${OUTPUT_NAME}")

    add_custom_command(
            TARGET "${TARGET}"
            POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E make_directory
            "$<TARGET_FILE_DIR:${TARGET}>/Shaders"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${OUTPUT_FILE}"
            "$<TARGET_FILE_DIR:${TARGET}>/Shaders/${OUTPUT_NAME}.spv"
            VERBATIM
    )
endfunction()

add_slang_shader(
        Noita
        update_items
        UpdateItems.slang
        computeMain
        compute
)

add_slang_shader(
        Noita
        draw_items_vert
        DrawItems.slang
        vertexMain
        vertex
)

add_slang_shader(
        Noita
        draw_items_frag
        DrawItems.slang
        fragmentMain
        fragment
)

target_link_libraries(Noita PRIVATE
        SDL3::SDL3
        Vulkan::Vulkan
)
