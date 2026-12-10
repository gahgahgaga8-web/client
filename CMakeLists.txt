cmake_minimum_required(VERSION 3.24)
project(QuartzOverlay LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Static CRT: the DLL is loaded into a sandboxed app, so don't depend on a VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
# Dear ImGui, pinned to a release tag (immediate-mode UI used for the HUD).
FetchContent_Declare(
  imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG        v1.91.9
  GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(imgui)

add_library(QuartzOverlay SHARED
  src/dllmain.cpp
  src/overlay.cpp
  src/input.cpp
  src/hud.cpp
  src/version.rc
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
)

target_include_directories(QuartzOverlay PRIVATE
  src
  ${imgui_SOURCE_DIR}
  ${imgui_SOURCE_DIR}/backends
)

target_compile_definitions(QuartzOverlay PRIVATE
  WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE
  IMGUI_DISABLE_DEBUG_TOOLS IMGUI_DISABLE_DEMO_WINDOWS
)

if(MSVC)
  target_compile_options(QuartzOverlay PRIVATE /W4 /permissive- /utf-8 /guard:cf)
  target_link_options(QuartzOverlay PRIVATE /GUARD:CF /DYNAMICBASE /NXCOMPAT)
endif()

target_link_libraries(QuartzOverlay PRIVATE d3d11 dxgi d3dcompiler)
