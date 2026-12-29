# Spaghetti engine: a static library.
#   Public API : engine/include/spaghetti/   (depends on SDL3 and glm, which therefore propagate to users)
#   Private    : engine/src/                  (Jolt, cgltf, stb, the GPU / pipeline / mesh internals)
add_library(spaghetti_engine STATIC
        src/engine.cpp
        src/input.cpp
        src/physics.cpp
        src/entity.cpp
        src/body_link.cpp
        src/animation.cpp
        src/audio.cpp
        src/net.cpp
        src/portmap.cpp
        src/renderer/renderer.cpp
        src/renderer/assets.cpp
        src/renderer/gpu.cpp
        src/renderer/mesh.cpp
        src/renderer/pipelines.cpp
        src/renderer/texture.cpp
        src/renderer/model.cpp
        src/renderer/font.cpp
        src/renderer/text.cpp
)
add_library(Spaghetti::Engine ALIAS spaghetti_engine)

target_include_directories(spaghetti_engine PUBLIC include)
target_include_directories(spaghetti_engine PRIVATE src)
target_include_directories(spaghetti_engine SYSTEM PRIVATE src/renderer/third_party)   # cgltf.h, stb_image.h, stb_truetype.h

target_link_libraries(spaghetti_engine PUBLIC SDL3::SDL3 glm::glm)
target_link_libraries(spaghetti_engine PRIVATE Jolt::Jolt)
if (WIN32)
    target_link_libraries(spaghetti_engine PRIVATE ws2_32)
endif ()   # static lib: still linked into the final executable, but its headers stay hidden
# SDL GPU / Vulkan clip space: depth 0..1. Keeps glm::perspective and the shadow ortho projection consistent.
target_compile_definitions(spaghetti_engine PUBLIC GLM_FORCE_DEPTH_ZERO_TO_ONE)

if (NOT MSVC)
    target_compile_options(spaghetti_engine PRIVATE -Wall -Wextra)
endif ()

# --- Shaders: GLSL -> SPIR-V in <build>/shaders/compiled. The engine finds them through SPAGHETTI_SHADER_DIR.
set(SHADER_OUT_DIR ${CMAKE_BINARY_DIR}/bin/shaders/compiled)
target_compile_definitions(spaghetti_engine PRIVATE SPAGHETTI_SHADER_DIR="${SHADER_OUT_DIR}")

find_program(GLSL_COMPILER NAMES glslc glslangValidator glslang)
set(SHADER_NAMES scene.vert scene.frag shadow.vert shadow.frag outline.vert outline.frag text.vert text.frag blur.vert blur.frag
        scene_skinned.vert shadow_skinned.vert outline_skinned.vert)
if (GLSL_COMPILER)
    get_filename_component(GLSL_COMPILER_NAME ${GLSL_COMPILER} NAME_WE)
    set(SHADER_OUTPUTS "")
    foreach (shader ${SHADER_NAMES})
        set(in  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${shader})
        set(out ${SHADER_OUT_DIR}/${shader}.spv)
        if (GLSL_COMPILER_NAME STREQUAL "glslc")
            set(compile_cmd ${GLSL_COMPILER} ${in} -o ${out})
        else ()
            set(compile_cmd ${GLSL_COMPILER} -V ${in} -o ${out})
        endif ()
        add_custom_command(
                OUTPUT ${out}
                COMMAND ${CMAKE_COMMAND} -E make_directory ${SHADER_OUT_DIR}
                COMMAND ${compile_cmd}
                DEPENDS ${in}
                COMMENT "Compiling shader ${shader}"
                VERBATIM)
        list(APPEND SHADER_OUTPUTS ${out})
    endforeach ()
    add_custom_target(spaghetti_shaders ALL DEPENDS ${SHADER_OUTPUTS})
    add_dependencies(spaghetti_engine spaghetti_shaders)
else ()
    message(FATAL_ERROR "No glslc / glslang found. Windows: tools/setup_windows.ps1. Nix: nix develop.")
endif ()
