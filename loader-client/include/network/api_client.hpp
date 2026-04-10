#pragma once

#include <string>
#include <string_view>

namespace sakura::network {

struct AuthRequest {
  std::wstring login;
  std::wstring password;
  std::wstring hwid;
};

struct AuthResponse {
  bool success{false};
  std::wstring subscription_status{L"none"};
  bool subscription_active{false};
  std::wstring subscription_until;
  std::wstring message{L"Unknown error"};
  unsigned long http_status{0};
  std::wstring raw_response;
};

class ApiClient {
 public:
  ApiClient(std::wstring host, bool use_https = true, unsigned short port = 443, std::wstring base_path = L"");

  [[nodiscard]] AuthResponse authorize(const AuthRequest& request) const;

 private:
  [[nodiscard]] AuthResponse post_json(std::wstring_view endpoint, std::wstring_view payload) const;
  [[nodiscard]] static std::wstring escape_json(std::wstring_view input);
  [[nodiscard]] static AuthResponse parse_auth_response(const std::wstring& body, unsigned long http_status);

  std::wstring host_;
  bool use_https_{true};
  unsigned short port_{443};
  std::wstring base_path_;
};

}  // namespace sakura::network
