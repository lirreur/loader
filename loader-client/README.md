# Loader Client Build

## Prerequisites

- Visual Studio 18 Community with C++ workload
- CMake from Visual Studio:
  `C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`

## Build core library (no UI)

```powershell
$cmake='C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
& $cmake -S loader-client -B loader-client\build-vs -G "Visual Studio 18 2026" -A x64 -DSAKURA_BUILD_UI=OFF
& $cmake --build loader-client\build-vs --config Release --target sakura_loader_core
```

## Build UI app (ImGui + DX11)

1. Place Dear ImGui sources in:
   `loader-client/third_party/imgui`
2. Configure with UI enabled:

```powershell
$cmake='C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
& $cmake -S loader-client -B loader-client\build-vs-ui -G "Visual Studio 18 2026" -A x64 -DSAKURA_BUILD_UI=ON
& $cmake --build loader-client\build-vs-ui --config Release --target sakura_loader_ui
```

## Runtime notes

- In the login screen, set `API Base URL` (for example: `https://your-domain.com`).
- `Login` field accepts either profile login or Firebase email.
- If you use local backend, set `http://127.0.0.1:3000`.
- Do not use static website URLs (e.g. plain GitHub Pages) as API base URL.
- `Open Website` button opens `Website URL` in the default browser.
