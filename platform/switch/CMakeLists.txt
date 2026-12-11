cmake_minimum_required(VERSION 3.20)
# Nintendo Switch (homebrew: devkitA64 + libnx), a separate cross-build like the Vita's.
# The desktop app itself (src/app: SDL3, SDL_GPU, Dear ImGui) on SDL3's homebrew Switch
# backend, with SDL_GPU drawn by deko3d (SDL's private GPU driver "deko3d"). The game code
# comes from the host recompilation (scripts/recompile.py), as for every port.
#
#   cmake -S platform/switch -B build-switch -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/Switch.cmake \
#         -DSDL3_DIR=<SDL3 with the deko3d driver>/lib/cmake/SDL3 -DDAYTONA_GEN_ROOT=build-daytona/gen
#   cmake --build build-switch      ->  build-switch/daytona.nro
project(daytona_switch LANGUAGES C CXX)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "NintendoSwitch")
    message(FATAL_ERROR "This directory needs devkitPro's Switch toolchain (-DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/Switch.cmake)")
endif()
get_filename_component(DAYTONA_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# The desktop's float rules (rules.md): no fast math, no FP contraction (AArch64 has a fused
# multiply-add, which rounds once where the TGP's code rounds twice).
add_compile_options(-Wall -Wextra -fno-fast-math -ffp-contract=off -ffunction-sections -fdata-sections)

set(DAYTONA_SWITCH_ROMSET "daytona" CACHE STRING "The game's ROM set: daytona93 or daytona")
set_property(CACHE DAYTONA_SWITCH_ROMSET PROPERTY STRINGS daytona93 daytona)
if(NOT DAYTONA_SWITCH_ROMSET MATCHES "^(daytona93|daytona)$")
    message(FATAL_ERROR "DAYTONA_SWITCH_ROMSET must be daytona93 or daytona")
endif()
set(DAYTONA_GEN_ROOT "${DAYTONA_ROOT}/build-${DAYTONA_SWITCH_ROMSET}/gen" CACHE PATH
    "The host-generated i960, TGP and 68000 C++ (scripts/recompile.py)")
foreach(path ${DAYTONA_SWITCH_ROMSET}/gen_table.cpp ${DAYTONA_SWITCH_ROMSET}_tgp/tgp_gen.cpp ${DAYTONA_SWITCH_ROMSET}_snd/snd_gen.cpp)
    if(NOT EXISTS "${DAYTONA_GEN_ROOT}/${path}")
        message(FATAL_ERROR "Missing ${DAYTONA_GEN_ROOT}/${path}. Run scripts/recompile.py with the HOST compiler first; no game code ships in the repository.")
    endif()
endforeach()

set(SOFTFLOAT_DIR "${DAYTONA_ROOT}/extern/softfloat")
set(YMFM_DIR "${DAYTONA_ROOT}/extern/ymfm/src")
set(IMGUI_DIR "${DAYTONA_ROOT}/extern/imgui")
foreach(path "${SOFTFLOAT_DIR}/source/softfloat_state.c" "${YMFM_DIR}/ymfm_opn.cpp" "${IMGUI_DIR}/imgui.cpp")
    if(NOT EXISTS "${path}")
        message(FATAL_ERROR "Missing dependency ${path}. Run python3 scripts/setup.py --no-build on the host first.")
    endif()
endforeach()

# SoftFloat as on the desktop (GCC platform header: AArch64 has __int128 and clz).
include("${DAYTONA_ROOT}/cmake/softfloat_sources.cmake")
add_library(softfloat STATIC ${SOFTFLOAT_SOURCES})
target_include_directories(softfloat PUBLIC "${SOFTFLOAT_DIR}/source/include"
    PRIVATE "${SOFTFLOAT_DIR}/build/Linux-x86_64-GCC" "${SOFTFLOAT_DIR}/source/8086-SSE")
target_compile_definitions(softfloat
    PUBLIC SOFTFLOAT_FAST_INT64 LITTLEENDIAN=1
        $<$<COMPILE_LANGUAGE:C>:THREAD_LOCAL=_Thread_local> $<$<COMPILE_LANGUAGE:CXX>:THREAD_LOCAL=__thread>
    PRIVATE SOFTFLOAT_ROUND_ODD INLINE_LEVEL=5 SOFTFLOAT_FAST_DIV32TO16 SOFTFLOAT_FAST_DIV64TO32)
target_compile_options(softfloat PRIVATE -w)

add_library(i960 STATIC "${DAYTONA_ROOT}/src/i960/isa.cpp" "${DAYTONA_ROOT}/src/i960/decode.cpp"
    "${DAYTONA_ROOT}/src/i960/reach.cpp" "${DAYTONA_ROOT}/src/i960/fp.cpp")
target_include_directories(i960 PUBLIC "${DAYTONA_ROOT}/src")
target_link_libraries(i960 PUBLIC softfloat)
add_library(trace STATIC "${DAYTONA_ROOT}/src/trace/trace.cpp")
target_include_directories(trace PUBLIC "${DAYTONA_ROOT}/src")
add_library(ymfm STATIC "${YMFM_DIR}/ymfm_opn.cpp" "${YMFM_DIR}/ymfm_adpcm.cpp" "${YMFM_DIR}/ymfm_ssg.cpp")
target_include_directories(ymfm SYSTEM PUBLIC "${YMFM_DIR}")
target_compile_options(ymfm PRIVATE -w)

# The desktop's runtime, unchanged.
set(RUNTIME_FILES cpu tgp m2_tgp_board geo raster video m2_board game_loop zip rom_import archive
    m2_replay_bus lockstep snd_cpu multipcm sound_board native_sample_mixer native_sound_sequencer
    native_sound_engine enhance comm_board)
set(RUNTIME_SOURCES)
foreach(name IN LISTS RUNTIME_FILES)
    list(APPEND RUNTIME_SOURCES "${DAYTONA_ROOT}/src/runtime/${name}.cpp")
endforeach()
add_library(runtime STATIC ${RUNTIME_SOURCES})
target_include_directories(runtime PUBLIC "${DAYTONA_ROOT}/src")
target_compile_definitions(runtime PUBLIC M2_ROMSET="${DAYTONA_SWITCH_ROMSET}")
target_link_libraries(runtime PUBLIC trace i960 ymfm)
set_source_files_properties("${DAYTONA_ROOT}/src/runtime/cpu.cpp" "${DAYTONA_ROOT}/src/runtime/geo.cpp"
    PROPERTIES COMPILE_OPTIONS "-Wno-unused-parameter;-Wno-sign-compare;-Wno-unused-but-set-variable;-Wno-attributes")
# The shared runtime's fast paths (src/runtime/fast_paths.h; the same results, as on the Vita).
option(DAYTONA_SWITCH_FAST_PATHS "Shared runtime fast paths (M2_FAST_BUS/TGP/CPU/GEO)" ON)
if(DAYTONA_SWITCH_FAST_PATHS)
    # M2_FAST_GEN: the runtime support M2_FAST_CPU needs (Cpu::work_ram); it runs the generated
    # code that is not rewritten unchanged (as on the Vita). PUBLIC: the generated code must see
    # the same Cpu and Lockstep layouts as the runtime.
    target_compile_definitions(runtime PUBLIC M2_FAST_BUS=1 M2_FAST_TGP=1 M2_FAST_CPU=1 M2_FAST_GEO=1 M2_FAST_GEN=1)
endif()
# (7z ROM sets: not on the Switch for now; use the .zip.)

# SDL3 with the homebrew Switch backend and the deko3d GPU driver.
find_package(SDL3 CONFIG REQUIRED)
set(SWITCH_SYSTEM_LIBS -Wl,--start-group SDL3::SDL3 deko3d EGL GLESv2 glapi drm_nouveau nx m -Wl,--end-group)

# Dear ImGui's shaders for deko3d: GLSL (platform/switch/imgui) to DKSH with uam, at build time.
find_program(DAYTONA_UAM uam HINTS "$ENV{DEVKITPRO}/tools/bin" REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(DKSH_DIR "${CMAKE_BINARY_DIR}/generated")
add_custom_command(OUTPUT "${DKSH_DIR}/imgui_dksh.h"
    COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/dksh_header.py" "${DAYTONA_UAM}"
            "${DKSH_DIR}/imgui_dksh.h" "${DKSH_DIR}/work"
            "dksh_imgui_vertex=vert:${CMAKE_CURRENT_SOURCE_DIR}/imgui/shader.vert"
            "dksh_imgui_fragment=frag:${CMAKE_CURRENT_SOURCE_DIR}/imgui/shader.frag"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/dksh_header.py" "${CMAKE_CURRENT_SOURCE_DIR}/imgui/shader.vert"
            "${CMAKE_CURRENT_SOURCE_DIR}/imgui/shader.frag"
    COMMENT "Compiling Dear ImGui's shaders for deko3d (uam)" VERBATIM)
# The hardware renderer's shaders (src/app/gpu/m2.hlsl, ported to GLSL in platform/switch/gpu) for deko3d.
set(M2_GLSL "${CMAKE_CURRENT_SOURCE_DIR}/gpu")
add_custom_command(OUTPUT "${DKSH_DIR}/m2_dksh.h"
    COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/dksh_header.py" "${DAYTONA_UAM}"
            "${DKSH_DIR}/m2_dksh.h" "${DKSH_DIR}/work"
            "dksh_vs_poly=vert:${M2_GLSL}/vs_poly.vert" "dksh_ps_poly=frag:${M2_GLSL}/ps_poly.frag"
            "dksh_vs_quad=vert:${M2_GLSL}/vs_quad.vert" "dksh_ps_quad=frag:${M2_GLSL}/ps_quad.frag"
            "dksh_ps_tiles_back=frag:${M2_GLSL}/tiles_common.glsl+${M2_GLSL}/ps_tiles_back.glsl"
            "dksh_ps_tiles_front=frag:${M2_GLSL}/tiles_common.glsl+${M2_GLSL}/ps_tiles_front.glsl"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/dksh_header.py" "${M2_GLSL}/vs_poly.vert" "${M2_GLSL}/ps_poly.frag"
            "${M2_GLSL}/vs_quad.vert" "${M2_GLSL}/ps_quad.frag" "${M2_GLSL}/tiles_common.glsl"
            "${M2_GLSL}/ps_tiles_back.glsl" "${M2_GLSL}/ps_tiles_front.glsl"
    COMMENT "Compiling the hardware renderer's shaders for deko3d (uam)" VERBATIM)
# ImGui's SDL_GPU backend picks its shaders by the driver's name: add deko3d's, in a copy of
# the pinned backend (extern/ is fetched, never edited).
set(SDLGPU3_SRC "${IMGUI_DIR}/backends/imgui_impl_sdlgpu3.cpp")
set(SDLGPU3_SWITCH "${CMAKE_BINARY_DIR}/generated/imgui_impl_sdlgpu3_switch.cpp")
file(READ "${SDLGPU3_SRC}" _sdlgpu3)
set(_anchor "    bd->VertexShader = SDL_CreateGPUShader(v->Device, &vertex_shader_info);")
string(FIND "${_sdlgpu3}" "${_anchor}" _at)
if(_at LESS 0)
    message(FATAL_ERROR "imgui_impl_sdlgpu3.cpp: the shader creation line was not found (ImGui updated?)")
endif()
string(REPLACE "${_anchor}" "    if (strcmp(driver, \"deko3d\") == 0) // Nintendo Switch (platform/switch)
    {
        vertex_shader_info.format = SDL_GPU_SHADERFORMAT_PRIVATE;
        vertex_shader_info.code = dksh_imgui_vertex;
        vertex_shader_info.code_size = sizeof(dksh_imgui_vertex);
        fragment_shader_info.format = SDL_GPU_SHADERFORMAT_PRIVATE;
        fragment_shader_info.code = dksh_imgui_fragment;
        fragment_shader_info.code_size = sizeof(dksh_imgui_fragment);
    }
${_anchor}" _sdlgpu3 "${_sdlgpu3}")
file(WRITE "${SDLGPU3_SWITCH}.tmp" "#include \"imgui_dksh.h\"\n${_sdlgpu3}")
file(COPY_FILE "${SDLGPU3_SWITCH}.tmp" "${SDLGPU3_SWITCH}" ONLY_IF_DIFFERENT) # (unchanged: not rebuilt)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${SDLGPU3_SRC}")

add_library(imgui STATIC "${IMGUI_DIR}/imgui.cpp" "${IMGUI_DIR}/imgui_draw.cpp" "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp" "${IMGUI_DIR}/imgui_demo.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp" "${SDLGPU3_SWITCH}" "${DKSH_DIR}/imgui_dksh.h")
target_include_directories(imgui SYSTEM PUBLIC "${IMGUI_DIR}" PRIVATE "${IMGUI_DIR}/backends" "${DKSH_DIR}")
target_link_libraries(imgui PUBLIC SDL3::SDL3)
target_compile_options(imgui PRIVATE -w)
target_compile_definitions(imgui PRIVATE IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS) # (no fork/exec on the Switch)

# The app: the desktop's own sources. The hardware renderer is compiled in but does not start
# (its shaders are SPIR-V/DXIL/MSL only): the software renderer draws.
file(GLOB GEN_SOURCES CONFIGURE_DEPENDS "${DAYTONA_GEN_ROOT}/${DAYTONA_SWITCH_ROMSET}/*.cpp")
list(APPEND GEN_SOURCES "${DAYTONA_GEN_ROOT}/${DAYTONA_SWITCH_ROMSET}_tgp/tgp_gen.cpp"
    "${DAYTONA_GEN_ROOT}/${DAYTONA_SWITCH_ROMSET}_snd/snd_gen.cpp")
set_source_files_properties(${GEN_SOURCES} PROPERTIES COMPILE_OPTIONS "-Wno-unused-label")
set(APP_DIR "${DAYTONA_ROOT}/src/app")
add_executable(daytona_switch
    "${APP_DIR}/main.cpp" "${APP_DIR}/launcher.cpp" "${APP_DIR}/launcher_switch.cpp" "${APP_DIR}/config.cpp" "${APP_DIR}/controls.cpp"
    "${APP_DIR}/ffb.cpp" "${APP_DIR}/link_socket.cpp" "${APP_DIR}/pacing.cpp" "${APP_DIR}/gpu/gpu_renderer.cpp"
    "${DKSH_DIR}/m2_dksh.h" ${GEN_SOURCES})
target_include_directories(daytona_switch PRIVATE "${DKSH_DIR}")
target_link_libraries(daytona_switch PRIVATE runtime imgui ${SWITCH_SYSTEM_LIBS})
target_link_options(daytona_switch PRIVATE -Wl,--gc-sections)
set_target_properties(daytona_switch PROPERTIES OUTPUT_NAME daytona SUFFIX ".elf")

# The Homebrew Menu's entry (NACP, and the NRO's icon when one is given: 256 x 256 JPEG).
set(DAYTONA_SWITCH_TITLE "Daytona USA" CACHE STRING "The Homebrew Menu's title")
set(DAYTONA_SWITCH_AUTHOR "daytona-arcade-recomp" CACHE STRING "The Homebrew Menu's author line")
set(DAYTONA_SWITCH_VERSION "0.1" CACHE STRING "The Homebrew Menu's version")
set(DAYTONA_SWITCH_ICON "" CACHE FILEPATH "The Homebrew Menu's icon (256 x 256 JPEG; empty: the default)")
set(_nacp "${CMAKE_BINARY_DIR}/daytona.nacp")
set(_icon)
if(DAYTONA_SWITCH_ICON)
    set(_icon "--icon=${DAYTONA_SWITCH_ICON}")
endif()
add_custom_command(TARGET daytona_switch POST_BUILD
    COMMAND nacptool --create "${DAYTONA_SWITCH_TITLE}" "${DAYTONA_SWITCH_AUTHOR}" "${DAYTONA_SWITCH_VERSION}" "${_nacp}"
    COMMAND elf2nro $<TARGET_FILE:daytona_switch> "${CMAKE_BINARY_DIR}/daytona.nro" ${_icon} "--nacp=${_nacp}"
    COMMENT "Building daytona.nro" VERBATIM)
