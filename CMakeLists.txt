cmake_minimum_required(VERSION 3.25)
project(SovietRats LANGUAGES C CXX)

include(FetchContent)

set(DOUBLE_PRECISION OFF)
# When turning this option on, the library will be compiled with debug symbols
set(GENERATE_DEBUG_SYMBOLS ON)
# When turning this option on, the library will override the default CMAKE_CXX_FLAGS_RELEASE values, otherwise they will use the platform defaults
set(OVERRIDE_CXX_FLAGS ON)
# When turning this option on, the library will be compiled in such a way to attempt to keep the simulation deterministic across platforms
set(CROSS_PLATFORM_DETERMINISTIC OFF)
# When turning this option on, the library will be compiled with interprocedural optimizations enabled, also known as link-time optimizations or link-time code generation.
set(INTERPROCEDURAL_OPTIMIZATION OFF)   # LTO makes MinGW builds very slow
# When turning this on, in Debug and Release mode, the library will emit extra code to ensure that the 4th component of a 3-vector is kept the same as the 3rd component
# Note that this currently only works using MSVC. Clang turns Float2 into a SIMD vector sometimes causing floating point exceptions (the option is ignored).
set(FLOATING_POINT_EXCEPTIONS_ENABLED OFF)
# This adds some overhead and Jolt doesn't use exceptions so by default it is off.
set(CPP_EXCEPTIONS_ENABLED OFF)
# This adds some overhead and Jolt doesn't use RTTI so by default it is off.
set(CPP_RTTI_ENABLED OFF)
# Jolt defaults this to ON, which would also turn on -Werror for our own project
# and Jolt itself has warnings (e.g. array-bounds on GCC 15) that break the build with it enabled.
set(ENABLE_ALL_WARNINGS OFF)
# Number of bits to use in ObjectLayer. Can be 16 or 32.
set(OBJECT_LAYER_BITS 16)

# Select X86 processor features to use, by default the library compiles with AVX2, if everything is off it will be SSE2 compatible.
set(USE_SSE4_1 ON)
set(USE_SSE4_2 ON)
set(USE_AVX ON)
set(USE_AVX2 ON)
set(USE_AVX512 OFF)
set(USE_LZCNT ON)
set(USE_TZCNT ON)
set(USE_F16C ON)
set(USE_FMADD ON)

# tools/setup_windows.ps1 puts a copy of Jolt in .deps; use it instead of cloning into every build folder.
if (EXISTS "${CMAKE_SOURCE_DIR}/.deps/JoltPhysics/Build/CMakeLists.txt")
    set(FETCHCONTENT_SOURCE_DIR_JOLTPHYSICS "${CMAKE_SOURCE_DIR}/.deps/JoltPhysics")
endif ()
FetchContent_Declare(
        JoltPhysics
        GIT_REPOSITORY "https://github.com/jrouwe/JoltPhysics"
        GIT_TAG "v5.7.0"
        SOURCE_SUBDIR "Build"
)
FetchContent_MakeAvailable(JoltPhysics)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if (MSVC)
    # 64 bit architecture
    set(CMAKE_VS_PLATFORM_TOOLSET_HOST_ARCHITECTURE "x64")

    # Set runtime library
    if (USE_STATIC_MSVC_RUNTIME_LIBRARY)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()

    # Set general compiler flags
    add_compile_options(/Zc:__cplusplus /MP /nologo /diagnostics:classic /FC /fp:except- /Zc:inline)

    # Enable warnings
    if (ENABLE_ALL_WARNINGS)
        add_compile_options(/Wall /WX)
    endif()

    # Optionally generate debug symbols
    if (GENERATE_DEBUG_SYMBOLS)
        add_compile_options(/Zi)
    endif()

    if (NOT CPP_RTTI_ENABLED)
        # Disable RTTI
        add_compile_options(/GR-)
    else()
        # Enable RTTI
        add_compile_options(/GR)
    endif()

    if (NOT CPP_EXCEPTIONS_ENABLED)
        # Remove any existing compiler flag that enables exceptions
        string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS ${CMAKE_CXX_FLAGS})

        # Disable warning about STL and compiler-generated types using noexcept when exceptions are disabled
        add_compile_options(/wd4577)
    else()
        # Enable exceptions
        add_compile_options(/EHsc)
    endif()

    if (OVERRIDE_CXX_FLAGS)
        # No buffer security checks, enable function-level linking, enable intrinsic functions, favor fast code
        set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /GS- /Gy /Oi /Ot")
    endif()

    # Set linker flags
    if (GENERATE_DEBUG_SYMBOLS)
        add_link_options(/DEBUG)
    endif()
    if ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "MSVC")
        if (CROSS_PLATFORM_DETERMINISTIC)
            add_compile_options(/fp:precise)
        else()
            add_compile_options(/fp:fast) # Clang doesn't use fast math because it cannot be turned off inside a single compilation unit
        endif()
    elseif ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang")
        add_compile_options(/showFilenames -Qunused-arguments) # Clang emits warnings about unused arguments such as /MP and /GL
    endif()
else()
    # Enable warnings
    if (ENABLE_ALL_WARNINGS)
        add_compile_options(-Wall -Werror)
    endif()

    # Optionally generate debug symbols
    if (GENERATE_DEBUG_SYMBOLS)
        add_compile_options(-g${JPH_DEBUG_SYMBOL_FORMAT})
    endif()

    if (NOT CPP_RTTI_ENABLED)
        # Disable RTTI
        add_compile_options(-fno-rtti)
    else()
        # Enable RTTI
        add_compile_options(-frtti)
    endif()

    if (NOT CPP_EXCEPTIONS_ENABLED)
        # Disable exception-handling
        add_compile_options(-fno-exceptions)
    else()
        # Enable exception-handling
        add_compile_options(-fexceptions)
    endif()

    if ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU")
        # Also disable -Wstringop-overflow or it will generate false positives that can't be disabled from code when link-time optimizations are enabled
        # Also disable -Wno-psabi to avoid messages of the form note: parameter passing for argument of type '...' changed in GCC 7.1
        add_compile_options(-Wno-stringop-overflow -Wno-psabi)
    endif()

    # Do not use -ffast-math since it creates too many inaccuracies under clang
    # FMA is not compatible with cross platform determinism
    if (CROSS_PLATFORM_DETERMINISTIC OR NOT USE_FMADD OR EMSCRIPTEN)
        add_compile_options(-ffp-contract=off)
    else()
        if (${CMAKE_SYSTEM_PROCESSOR} MATCHES "^x86")
            # On x86 our FMA intrinsics are preserved
            add_compile_options(-ffp-contract=fast)
        else()
            # On ARM (and maybe other platforms) using 'fast' mode actually replaces a FMA intrinsic in Debug / when using LTO (?) with a 'mul' and an 'add' causing us to lose precision
            add_compile_options(-ffp-contract=on)
        endif()
    endif()

    # See https://github.com/jrouwe/JoltPhysics/issues/922. When compiling with DOUBLE_PRECISION=YES and CMAKE_OSX_DEPLOYMENT_TARGET=10.12 clang triggers a warning that we silence here.
    if ("${CMAKE_SYSTEM_NAME}" MATCHES "Darwin" AND "${CMAKE_CXX_COMPILER_ID}" STREQUAL "AppleClang")
        add_compile_options(-faligned-allocation)
    endif()

    # Set compiler flags for various configurations
    set(CMAKE_CXX_FLAGS_DISTRIBUTION "${CMAKE_CXX_FLAGS_RELEASE}")
endif()

# Set linker flags
set(CMAKE_EXE_LINKER_FLAGS_DISTRIBUTION "${CMAKE_EXE_LINKER_FLAGS_RELEASE}")

# Enable link time optimization in Release and Distribution mode if requested and available
SET_INTERPROCEDURAL_OPTIMIZATION()

find_package(SDL3 REQUIRED CONFIG)
if (EXISTS "${CMAKE_SOURCE_DIR}/.deps/glm/glm/CMakeLists.txt")
    add_subdirectory(.deps/glm/glm ${CMAKE_BINARY_DIR}/_glm EXCLUDE_FROM_ALL)
else ()
    find_package(glm REQUIRED CONFIG)
endif ()
if (WIN32)
    add_custom_target(copy_sdl3 ALL COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:SDL3::SDL3-shared> ${CMAKE_BINARY_DIR}/bin/SDL3.dll)
endif ()

# Jolt's headers are noisy under -Wall -Wextra: treat them as system headers.
get_target_property(JOLT_INCLUDES Jolt INTERFACE_INCLUDE_DIRECTORIES)
set_target_properties(Jolt PROPERTIES INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${JOLT_INCLUDES}")

# One output folder, so the executables find SDL3.dll and the shaders next to themselves.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
if (MINGW)
    add_link_options(-static)   # no libstdc++ / winpthread DLLs to ship; SDL3 stays a DLL
endif ()

add_subdirectory(engine)   # static library: Spaghetti::Engine
if (EXISTS "${CMAKE_SOURCE_DIR}/game/CMakeLists.txt")
    add_subdirectory(game)     # the game executable
endif ()

# --- Tests -------------------------------------------------------------------------------------
include(CTest)
if (BUILD_TESTING)
    add_executable(entity_test tests/entity_test.cpp)
    add_executable(physics_test tests/physics_test.cpp)
    add_executable(animation_test tests/animation_test.cpp)
    target_compile_definitions(animation_test PRIVATE RATS_ASSETS="${CMAKE_SOURCE_DIR}/assets")
    foreach (t entity_test physics_test animation_test)
        target_link_libraries(${t} PRIVATE Spaghetti::Engine)
        if (NOT MSVC)
            target_compile_options(${t} PRIVATE -Wall -Wextra)
        endif ()
        add_test(NAME ${t} COMMAND ${t})
    endforeach ()
    if (TARGET rats_sim)
        add_executable(sim_test tests/sim_test.cpp)
        target_link_libraries(sim_test PRIVATE rats_sim)
        target_compile_definitions(sim_test PRIVATE RATS_ASSETS="${CMAKE_SOURCE_DIR}/assets")
        foreach (part RANGE 7)   # side by side with ctest -j
            add_test(NAME sim_test_${part} COMMAND sim_test ${part} 8)
        endforeach ()
        add_executable(lang_test tests/lang_test.cpp)
        target_link_libraries(lang_test PRIVATE rats_sim rats_text)
        target_compile_definitions(lang_test PRIVATE RATS_SOURCE="${CMAKE_SOURCE_DIR}")
        add_test(NAME lang_test COMMAND lang_test)
        add_executable(settings_test tests/settings_test.cpp)
        target_link_libraries(settings_test PRIVATE rats_text)
        add_test(NAME settings_test COMMAND settings_test)
        add_executable(net_test tests/net_test.cpp)
        target_link_libraries(net_test PRIVATE rats_net)
        target_compile_definitions(net_test PRIVATE RATS_ASSETS="${CMAKE_SOURCE_DIR}/assets")
        if (WIN32)
            target_link_libraries(net_test PRIVATE ws2_32)   # it plays a router
        endif ()
        add_test(NAME net_test COMMAND net_test)
    endif ()
    # physics_test builds a mesh by hand, which needs the engine's private mesh type.
    target_include_directories(physics_test PRIVATE engine/src)
endif ()
