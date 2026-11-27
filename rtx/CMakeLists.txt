# gta2_rtx.dll: the optional RTX Remix renderer (Windows x64 only).
#
# A 64-bit port of gebdag/gta2-rtx-remix's gta2dx9.dll (MIT, LICENSE.gta2-rtx-remix),
# driven by the port through src/render/gta2_rtx_api.h. Built with the same llvm-mingw
# toolchain as the game; C++ and its runtime stay inside this DLL (static libc++), so
# the game itself remains plain C and runs without it.
cmake_minimum_required(VERSION 3.20)
enable_language(CXX)

set(GTA2_RTX_SOURCES
    src/recomp_main.cpp
    src/host.cpp
    src/world_view.cpp
    src/log.cpp
    src/texture_store.cpp
    src/overlay.cpp
    src/live_geometry.cpp
    src/ground.cpp
    src/remix_api.cpp
    src/remix_lights.cpp
    src/debug_overlay.cpp
    src/synthetic_lights.cpp
    src/settings.cpp
    src/frame_limiter.cpp
    src/time_of_day.cpp
    src/hud_pass.cpp
    src/gibs.cpp
    src/light_bench.cpp
    engine/camera.cpp
    engine/gta2_map.cpp
    engine/gta2_style.cpp
    engine/renderer.cpp
    engine/world_mesh.cpp
    deps/imgui/imgui.cpp
    deps/imgui/imgui_draw.cpp
    deps/imgui/imgui_tables.cpp
    deps/imgui/imgui_widgets.cpp
    deps/imgui/backends/imgui_impl_dx9.cpp
    deps/imgui/backends/imgui_impl_win32.cpp)

add_library(gta2_rtx SHARED ${GTA2_RTX_SOURCES})
set_target_properties(gta2_rtx PROPERTIES PREFIX "" OUTPUT_NAME gta2_rtx
                      CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_include_directories(gta2_rtx PRIVATE src engine deps/imgui deps/bridge_api)
target_compile_definitions(gta2_rtx PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS WIN32_LEAN_AND_MEAN)
if(NOT MSVC)
    target_compile_options(gta2_rtx PRIVATE -fms-extensions -Wno-unused-parameter -Wno-unknown-pragmas
                           -Wno-missing-field-initializers)
    # No libc++ / unwinder DLLs to ship beside it.
    target_link_options(gta2_rtx PRIVATE -static -static-libgcc -static-libstdc++)
endif()
# No d3d9 import: Direct3DCreate9 comes from the Remix runtime by full path (engine/renderer.cpp).
target_link_libraries(gta2_rtx PRIVATE user32 gdi32 psapi dwmapi winmm imm32)
