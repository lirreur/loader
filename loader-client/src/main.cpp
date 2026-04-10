#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <d3d11.h>
#include <tchar.h>

#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#include "app/app_state.hpp"
#include "network/api_client.hpp"
#include "ui/sakura_theme.hpp"

#include <utility>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND window_handle, UINT message, WPARAM w_param, LPARAM l_param);

namespace {

constexpr const wchar_t* kApiHost = L"127.0.0.1";
constexpr bool kUseHttps = false;
constexpr unsigned short kApiPort = 3000;

ID3D11Device* g_d3d_device = nullptr;
ID3D11DeviceContext* g_d3d_device_context = nullptr;
IDXGISwapChain* g_swap_chain = nullptr;
ID3D11RenderTargetView* g_main_render_target_view = nullptr;

void CreateRenderTarget() {
  ID3D11Texture2D* back_buffer = nullptr;
  g_swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer));
  g_d3d_device->CreateRenderTargetView(back_buffer, nullptr, &g_main_render_target_view);
  back_buffer->Release();
}

void CleanupRenderTarget() {
  if (g_main_render_target_view) {
    g_main_render_target_view->Release();
    g_main_render_target_view = nullptr;
  }
}

bool CreateDeviceD3D(HWND window_handle) {
  DXGI_SWAP_CHAIN_DESC swap_chain_desc{};
  swap_chain_desc.BufferCount = 2;
  swap_chain_desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  swap_chain_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  swap_chain_desc.OutputWindow = window_handle;
  swap_chain_desc.SampleDesc.Count = 1;
  swap_chain_desc.Windowed = TRUE;
  swap_chain_desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

  constexpr D3D_FEATURE_LEVEL feature_levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
  D3D_FEATURE_LEVEL feature_level{};
  const HRESULT result = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, feature_levels,
                                                       ARRAYSIZE(feature_levels), D3D11_SDK_VERSION, &swap_chain_desc,
                                                       &g_swap_chain, &g_d3d_device, &feature_level, &g_d3d_device_context);

  if (FAILED(result)) {
    return false;
  }

  CreateRenderTarget();
  return true;
}

void CleanupDeviceD3D() {
  CleanupRenderTarget();
  if (g_swap_chain) {
    g_swap_chain->Release();
    g_swap_chain = nullptr;
  }
  if (g_d3d_device_context) {
    g_d3d_device_context->Release();
    g_d3d_device_context = nullptr;
  }
  if (g_d3d_device) {
    g_d3d_device->Release();
    g_d3d_device = nullptr;
  }
}

LRESULT WINAPI WndProc(HWND window_handle, UINT message, WPARAM w_param, LPARAM l_param) {
  if (ImGui_ImplWin32_WndProcHandler(window_handle, message, w_param, l_param)) {
    return true;
  }

  switch (message) {
    case WM_SIZE:
      if (g_d3d_device != nullptr && w_param != SIZE_MINIMIZED) {
        CleanupRenderTarget();
        g_swap_chain->ResizeBuffers(0, static_cast<UINT>(LOWORD(l_param)), static_cast<UINT>(HIWORD(l_param)),
                                    DXGI_FORMAT_UNKNOWN, 0);
        CreateRenderTarget();
      }
      return 0;
    case WM_SYSCOMMAND:
      if ((w_param & 0xfff0) == SC_KEYMENU) {
        return 0;
      }
      break;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
    default:
      break;
  }

  return DefWindowProcW(window_handle, message, w_param, l_param);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int cmd_show) {
  WNDCLASSEXW window_class{};
  window_class.cbSize = sizeof(window_class);
  window_class.style = CS_CLASSDC;
  window_class.lpfnWndProc = WndProc;
  window_class.hInstance = instance;
  window_class.lpszClassName = L"SakuraLoaderWindow";
  RegisterClassExW(&window_class);

  HWND window_handle =
      CreateWindowW(window_class.lpszClassName, L"Sakura Loader", WS_OVERLAPPEDWINDOW, 100, 100, 620, 420, nullptr, nullptr,
                    window_class.hInstance, nullptr);

  if (!CreateDeviceD3D(window_handle)) {
    CleanupDeviceD3D();
    UnregisterClassW(window_class.lpszClassName, window_class.hInstance);
    return 1;
  }

  ShowWindow(window_handle, cmd_show);
  UpdateWindow(window_handle);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

  sakura::ui::ApplySakuraTheme();
  ImGui_ImplWin32_Init(window_handle);
  ImGui_ImplDX11_Init(g_d3d_device, g_d3d_device_context);

  sakura::network::ApiClient api_client(kApiHost, kUseHttps, kApiPort);
  sakura::app::AppState app_state(std::move(api_client));

  bool is_running = true;
  while (is_running) {
    MSG message{};
    while (PeekMessageW(&message, nullptr, 0U, 0U, PM_REMOVE)) {
      TranslateMessage(&message);
      DispatchMessageW(&message);
      if (message.message == WM_QUIT) {
        is_running = false;
      }
    }
    if (!is_running) {
      break;
    }

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    app_state.render();

    ImGui::Render();
    constexpr float clear_color[4] = {0.06f, 0.06f, 0.06f, 1.0f};
    g_d3d_device_context->OMSetRenderTargets(1, &g_main_render_target_view, nullptr);
    g_d3d_device_context->ClearRenderTargetView(g_main_render_target_view, clear_color);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

    g_swap_chain->Present(1, 0);
  }

  ImGui_ImplDX11_Shutdown();
  ImGui_ImplWin32_Shutdown();
  ImGui::DestroyContext();

  CleanupDeviceD3D();
  DestroyWindow(window_handle);
  UnregisterClassW(window_class.lpszClassName, window_class.hInstance);

  return 0;
}
