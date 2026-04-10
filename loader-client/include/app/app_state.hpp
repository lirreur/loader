#pragma once

#include <future>
#include <string>
#include <string_view>

#include "network/api_client.hpp"

namespace sakura::app {

enum class AppScreen {
  Login,
  Checking,
  Main,
  Injected,
};

class AppState {
 public:
  explicit AppState(network::ApiClient api_client);

  void render();

 private:
  void render_login();
  void render_checking();
  void render_main();
  void render_ready();
  void begin_authorization();
  void poll_authorization();
  void open_website() const;
  bool reconfigure_api_client_from_url();

  static std::wstring utf8_to_wide(const char* value);
  static std::string wide_to_utf8(std::wstring_view value);

  network::ApiClient api_client_;
  AppScreen screen_{AppScreen::Login};

  std::future<network::AuthResponse> auth_task_;
  bool auth_in_flight_{false};

  network::AuthResponse last_response_{};
  char login_[128]{};
  char password_[128]{};
  char api_base_url_[256]{"http://127.0.0.1:3000"};
  char website_url_[256]{"https://sakura-cheat.lol/"};
  std::string ui_message_;
  std::wstring cached_hwid_;
};

}  // namespace sakura::app
