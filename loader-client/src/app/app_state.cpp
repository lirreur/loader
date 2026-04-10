#include "app/app_state.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <winhttp.h>

#include <imgui.h>

#include <chrono>
#include <future>
#include <string>
#include <utility>

#include "system/hwid.hpp"

namespace sakura::app {

namespace {

struct ParsedApiUrl {
  std::wstring host;
  bool use_https{false};
  unsigned short port{80};
  std::wstring path;
};

bool parse_api_url(std::wstring_view input, ParsedApiUrl& out) {
  if (input.empty()) {
    return false;
  }

  URL_COMPONENTS components{};
  components.dwStructSize = sizeof(components);
  components.dwSchemeLength = static_cast<DWORD>(-1);
  components.dwHostNameLength = static_cast<DWORD>(-1);
  components.dwUrlPathLength = static_cast<DWORD>(-1);

  std::wstring url(input);
  if (!WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0, &components)) {
    return false;
  }

  if (!components.lpszHostName || components.dwHostNameLength == 0) {
    return false;
  }

  out.host.assign(components.lpszHostName, components.dwHostNameLength);
  out.use_https = components.nScheme == INTERNET_SCHEME_HTTPS;
  out.port = components.nPort;
  if (components.lpszUrlPath && components.dwUrlPathLength > 0) {
    out.path.assign(components.lpszUrlPath, components.dwUrlPathLength);
  } else {
    out.path.clear();
  }
  if (out.port == 0) {
    out.port = static_cast<unsigned short>(out.use_https ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT);
  }
  return true;
}

}  // namespace

AppState::AppState(network::ApiClient api_client) : api_client_(std::move(api_client)) {}

void AppState::render() {
  if (auth_in_flight_) {
    poll_authorization();
  }

  switch (screen_) {
    case AppScreen::Login:
      render_login();
      break;
    case AppScreen::Checking:
      render_checking();
      break;
    case AppScreen::Main:
      render_main();
      break;
    case AppScreen::Injected:
      render_ready();
      break;
  }
}

void AppState::render_login() {
  ImGui::SetNextWindowSize(ImVec2(560.0f, 500.0f), ImGuiCond_FirstUseEver);
  ImGui::Begin("Sakura Loader");

  ImGui::TextUnformatted("Login or Email");
  ImGui::InputText("##login", login_, IM_ARRAYSIZE(login_));
  ImGui::TextDisabled("Use the same credentials as on your Firebase website.");

  ImGui::Spacing();
  ImGui::TextUnformatted("Password");
  ImGui::InputText("##password", password_, IM_ARRAYSIZE(password_), ImGuiInputTextFlags_Password);

  ImGui::Spacing();
  ImGui::TextUnformatted("API Base URL");
  ImGui::InputText("##api_base_url", api_base_url_, IM_ARRAYSIZE(api_base_url_));
  ImGui::TextDisabled("Use backend URL, e.g. http://127.0.0.1:3000 or https://api.your-domain.com");

  ImGui::Spacing();
  if (ImGui::Button("Authorize", ImVec2(-1.0f, 36.0f))) {
    begin_authorization();
  }

  ImGui::Spacing();
  ImGui::TextUnformatted("Website URL");
  ImGui::InputText("##website_url", website_url_, IM_ARRAYSIZE(website_url_));
  if (ImGui::Button("Open Website", ImVec2(-1.0f, 28.0f))) {
    open_website();
  }

  if (cached_hwid_.empty()) {
    cached_hwid_ = system::HwidProvider::get_hwid();
  }
  ImGui::Spacing();
  ImGui::TextWrapped("HWID: %s", wide_to_utf8(cached_hwid_).c_str());
  if (ImGui::Button("Refresh HWID", ImVec2(-1.0f, 28.0f))) {
    cached_hwid_ = system::HwidProvider::get_hwid();
  }

  if (!ui_message_.empty()) {
    ImGui::Spacing();
    ImGui::TextWrapped("%s", ui_message_.c_str());
  }

  if (last_response_.http_status != 0) {
    ImGui::Text("Last HTTP Status: %lu", last_response_.http_status);
  }

  ImGui::End();
}

void AppState::render_checking() {
  ImGui::SetNextWindowSize(ImVec2(460.0f, 190.0f), ImGuiCond_Always);
  ImGui::Begin("Sakura Loader");
  ImGui::TextUnformatted("Checking credentials and subscription...");
  ImGui::Spacing();
  ImGui::ProgressBar(0.65f, ImVec2(-1.0f, 14.0f));
  ImGui::Spacing();
  ImGui::TextUnformatted("Please wait");
  ImGui::End();
}

void AppState::render_main() {
  ImGui::SetNextWindowSize(ImVec2(500.0f, 320.0f), ImGuiCond_Always);
  ImGui::Begin("Sakura Loader");

  ImGui::TextUnformatted("Authorized");
  ImGui::Separator();
  const bool is_active = last_response_.subscription_active;
  ImGui::Text("Subscription: %s", wide_to_utf8(last_response_.subscription_status).c_str());
  ImGui::SameLine();
  if (is_active) {
    ImGui::TextColored(ImVec4(0.55f, 1.0f, 0.70f, 1.0f), "ACTIVE");
  } else {
    ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.65f, 1.0f), "EXPIRED");
  }

  if (!last_response_.subscription_until.empty()) {
    ImGui::Text("Subscription until: %s", wide_to_utf8(last_response_.subscription_until).c_str());
  }
  ImGui::TextWrapped("Message: %s", wide_to_utf8(last_response_.message).c_str());
  ImGui::Text("HTTP Status: %lu", last_response_.http_status);
  if (!cached_hwid_.empty()) {
    ImGui::TextWrapped("Current HWID: %s", wide_to_utf8(cached_hwid_).c_str());
  }
  ImGui::Spacing();

  if (ImGui::Button("Continue", ImVec2(-1.0f, 36.0f))) {
    screen_ = AppScreen::Injected;
  }
  if (ImGui::Button("Back to Login", ImVec2(-1.0f, 32.0f))) {
    screen_ = AppScreen::Login;
  }

  ImGui::End();
}

void AppState::render_ready() {
  ImGui::SetNextWindowSize(ImVec2(460.0f, 200.0f), ImGuiCond_Always);
  ImGui::Begin("Sakura Loader");
  ImGui::TextUnformatted("Ready for next action.");
  ImGui::TextUnformatted("Use this state as post-auth application screen.");
  ImGui::Spacing();
  if (ImGui::Button("Back to Main", ImVec2(-1.0f, 36.0f))) {
    screen_ = AppScreen::Main;
  }
  ImGui::End();
}

void AppState::begin_authorization() {
  if (auth_in_flight_) {
    return;
  }

  if (login_[0] == '\0' || password_[0] == '\0') {
    ui_message_ = "Login/email and password are required.";
    screen_ = AppScreen::Login;
    return;
  }

  if (!reconfigure_api_client_from_url()) {
    screen_ = AppScreen::Login;
    ui_message_ = "Invalid API URL. Example: http://127.0.0.1:3000";
    return;
  }

  ui_message_.clear();
  screen_ = AppScreen::Checking;
  auth_in_flight_ = true;

  const std::wstring login = utf8_to_wide(login_);
  const std::wstring password = utf8_to_wide(password_);
  cached_hwid_ = system::HwidProvider::get_hwid();
  const std::wstring hwid = cached_hwid_;

  auth_task_ = std::async(std::launch::async, [this, login, password, hwid] {
    const network::AuthRequest request{
        .login = login,
        .password = password,
        .hwid = hwid,
    };
    return api_client_.authorize(request);
  });
}

void AppState::poll_authorization() {
  if (!auth_in_flight_) {
    return;
  }

  using namespace std::chrono_literals;
  if (auth_task_.wait_for(0ms) != std::future_status::ready) {
    return;
  }

  auth_in_flight_ = false;
  try {
    last_response_ = auth_task_.get();
  } catch (...) {
    screen_ = AppScreen::Login;
    ui_message_ = "Authorization request failed.";
    return;
  }

  if (last_response_.success) {
    screen_ = AppScreen::Main;
    ui_message_ = wide_to_utf8(last_response_.message);
  } else {
    screen_ = AppScreen::Login;
    ui_message_ = wide_to_utf8(last_response_.message);
    if (ui_message_.empty()) {
      ui_message_ = "Authorization failed.";
    }
  }
}

std::wstring AppState::utf8_to_wide(const char* value) {
  if (!value || value[0] == '\0') {
    return {};
  }

  const int required_size = MultiByteToWideChar(CP_UTF8, 0, value, -1, nullptr, 0);
  if (required_size <= 0) {
    return {};
  }

  std::wstring converted(static_cast<size_t>(required_size), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, value, -1, converted.data(), required_size);
  if (!converted.empty() && converted.back() == L'\0') {
    converted.pop_back();
  }
  return converted;
}

std::string AppState::wide_to_utf8(std::wstring_view value) {
  if (value.empty()) {
    return {};
  }

  const int required_size =
      WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
  if (required_size <= 0) {
    return {};
  }

  std::string converted(static_cast<size_t>(required_size), '\0');
  WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), converted.data(), required_size, nullptr,
                      nullptr);
  return converted;
}

void AppState::open_website() const {
  const std::wstring url = utf8_to_wide(website_url_);
  if (url.empty()) {
    return;
  }
  ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

bool AppState::reconfigure_api_client_from_url() {
  ParsedApiUrl parsed{};
  if (!parse_api_url(utf8_to_wide(api_base_url_), parsed)) {
    return false;
  }

  api_client_ = network::ApiClient(parsed.host, parsed.use_https, parsed.port, parsed.path);
  return true;
}

}  // namespace sakura::app
