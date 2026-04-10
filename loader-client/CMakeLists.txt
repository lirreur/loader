cmake_minimum_required(VERSION 3.21)
project(sakura_loader_client LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SAKURA_BUILD_UI "Build ImGui + DX11 desktop app" ON)

add_library(sakura_loader_core STATIC
  src/network/api_client.cpp
  src/system/hwid.cpp
)

target_include_directories(sakura_loader_core
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(sakura_loader_core
  PUBLIC
    winhttp
)

if(SAKURA_BUILD_UI)
  set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui" CACHE PATH "Path to Dear ImGui")

  if(EXISTS "${IMGUI_DIR}/imgui.h")
    add_executable(sakura_loader_ui WIN32
      src/main.cpp
      src/app/app_state.cpp
      src/ui/sakura_theme.cpp
      "${IMGUI_DIR}/imgui.cpp"
      "${IMGUI_DIR}/imgui_draw.cpp"
      "${IMGUI_DIR}/imgui_tables.cpp"
      "${IMGUI_DIR}/imgui_widgets.cpp"
      "${IMGUI_DIR}/backends/imgui_impl_win32.cpp"
      "${IMGUI_DIR}/backends/imgui_impl_dx11.cpp"
    )

    target_include_directories(sakura_loader_ui
      PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${IMGUI_DIR}
        ${IMGUI_DIR}/backends
    )

    target_link_libraries(sakura_loader_ui
      PRIVATE
        sakura_loader_core
        d3d11
        dxgi
        shell32
    )
  else()
    message(WARNING "SAKURA_BUILD_UI=ON but Dear ImGui was not found at ${IMGUI_DIR}.")
  endif()
endif()
