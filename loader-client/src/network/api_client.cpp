#include "network/api_client.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <cctype>
#include <cwctype>
#include <regex>
#include <string>
#include <string_view>
#include <vector>

#pragma comment(lib, "winhttp.lib")

namespace {

std::wstring utf8_to_wide(const std::string& input) {
  if (input.empty()) {
    return {};
  }

  const int size = MultiByteToWideChar(CP_UTF8, 0, input.c_str(), static_cast<int>(input.size()), nullptr, 0);
  if (size <= 0) {
    return {};
  }

  std::wstring output(static_cast<size_t>(size), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, input.c_str(), static_cast<int>(input.size()), output.data(), size);
  return output;
}

std::string wide_to_utf8(const std::wstring& input) {
  if (input.empty()) {
    return {};
  }

  const int size = WideCharToMultiByte(CP_UTF8, 0, input.c_str(), static_cast<int>(input.size()), nullptr, 0, nullptr, nullptr);
  if (size <= 0) {
    return {};
  }

  std::string output(static_cast<size_t>(size), '\0');
  WideCharToMultiByte(CP_UTF8, 0, input.c_str(), static_cast<int>(input.size()), output.data(), size, nullptr, nullptr);
  return output;
}

bool extract_bool_field(const std::string& json, const char* field_name, bool fallback) {
  const std::regex pattern(std::string("\"") + field_name + "\"\\s*:\\s*(true|false)", std::regex::icase);
  std::smatch match;
  if (!std::regex_search(json, match, pattern) || match.size() < 2) {
    return fallback;
  }
  std::string value = match[1].str();
  std::ranges::transform(value, value.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
  return value == "true";
}

std::wstring extract_string_field(const std::string& json, const char* field_name, const wchar_t* fallback) {
  const std::regex pattern(std::string("\"") + field_name + "\"\\s*:\\s*\"([^\"]*)\"", std::regex::icase);
  std::smatch match;
  if (!std::regex_search(json, match, pattern) || match.size() < 2) {
    return fallback;
  }
  return utf8_to_wide(match[1].str());
}

std::wstring normalize_base_path(std::wstring path) {
  if (path.empty() || path == L"/") {
    return {};
  }

  if (path.front() != L'/') {
    path.insert(path.begin(), L'/');
  }

  while (!path.empty() && path.back() == L'/') {
    path.pop_back();
  }

  if (path == L"/") {
    return {};
  }

  return path;
}

bool is_loopback_host(const std::wstring& host) {
  std::wstring normalized = host;
  std::ranges::transform(normalized, normalized.begin(), [](wchar_t ch) { return static_cast<wchar_t>(std::towlower(ch)); });
  return normalized == L"127.0.0.1" || normalized == L"localhost" || normalized == L"::1" || normalized == L"[::1]";
}

std::wstring winhttp_error_to_message(DWORD code) {
  switch (code) {
    case ERROR_WINHTTP_TIMEOUT:
      return L"timeout";
    case ERROR_WINHTTP_CANNOT_CONNECT:
      return L"cannot connect";
    case ERROR_WINHTTP_CONNECTION_ERROR:
      return L"connection error";
    case ERROR_WINHTTP_NAME_NOT_RESOLVED:
      return L"name not resolved";
    case ERROR_WINHTTP_SECURE_FAILURE:
      return L"TLS/secure failure";
    case ERROR_WINHTTP_INVALID_URL:
      return L"invalid URL";
    case ERROR_WINHTTP_UNRECOGNIZED_SCHEME:
      return L"unrecognized URL scheme";
    default:
      return L"winhttp error";
  }
}

sakura::network::AuthResponse make_transport_error(const wchar_t* stage) {
  const DWORD code = GetLastError();
  sakura::network::AuthResponse response{};
  response.success = false;
  response.http_status = 0;
  response.message =
      std::wstring(stage) + L": " + winhttp_error_to_message(code) + L" (code " + std::to_wstring(code) + L")";
  return response;
}

}  // namespace

namespace sakura::network {

ApiClient::ApiClient(std::wstring host, bool use_https, unsigned short port, std::wstring base_path)
    : host_(std::move(host)), use_https_(use_https), port_(port), base_path_(normalize_base_path(std::move(base_path))) {}

AuthResponse ApiClient::authorize(const AuthRequest& request) const {
  const std::wstring payload = L"{\"login\":\"" + escape_json(request.login) + L"\",\"password\":\"" + escape_json(request.password) +
                               L"\",\"hwid\":\"" + escape_json(request.hwid) + L"\"}";
  return post_json(L"/api/auth", payload);
}

AuthResponse ApiClient::post_json(std::wstring_view endpoint, std::wstring_view payload) const {
  const DWORD access_type = is_loopback_host(host_) ? WINHTTP_ACCESS_TYPE_NO_PROXY : WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY;
  HINTERNET session = WinHttpOpen(L"SakuraLoader/1.0", access_type, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (!session) {
    return make_transport_error(L"WinHttpOpen failed");
  }

  WinHttpSetTimeouts(session, 5000, 5000, 10000, 10000);

  HINTERNET connect = WinHttpConnect(session, host_.c_str(), port_, 0);
  if (!connect) {
    WinHttpCloseHandle(session);
    return make_transport_error(L"WinHttpConnect failed");
  }

  const DWORD flags = use_https_ ? WINHTTP_FLAG_SECURE : 0;
  std::wstring endpoint_path;
  endpoint_path.reserve(base_path_.size() + endpoint.size() + 1);
  endpoint_path += base_path_;
  if (endpoint.empty() || endpoint.front() != L'/') {
    endpoint_path += L'/';
  }
  endpoint_path += endpoint;
  HINTERNET request = WinHttpOpenRequest(connect, L"POST", endpoint_path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                         WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
  if (!request) {
    WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return make_transport_error(L"WinHttpOpenRequest failed");
  }

  const std::string payload_utf8 = wide_to_utf8(std::wstring(payload));
  static constexpr wchar_t kJsonHeaders[] = L"Content-Type: application/json\r\n";

  BOOL sent = WinHttpSendRequest(request, kJsonHeaders, static_cast<DWORD>(-1L), const_cast<char*>(payload_utf8.data()),
                                 static_cast<DWORD>(payload_utf8.size()), static_cast<DWORD>(payload_utf8.size()), 0);
  if (!sent || !WinHttpReceiveResponse(request, nullptr)) {
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return make_transport_error(L"HTTP send/receive failed");
  }

  DWORD http_status = 0;
  DWORD status_size = sizeof(http_status);
  WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &http_status,
                      &status_size, WINHTTP_NO_HEADER_INDEX);

  std::string response_utf8;
  while (true) {
    DWORD available = 0;
    if (!WinHttpQueryDataAvailable(request, &available) || available == 0) {
      break;
    }

    std::vector<char> chunk(static_cast<size_t>(available));
    DWORD downloaded = 0;
    if (!WinHttpReadData(request, chunk.data(), available, &downloaded) || downloaded == 0) {
      break;
    }
    response_utf8.append(chunk.data(), chunk.data() + downloaded);
  }

  WinHttpCloseHandle(request);
  WinHttpCloseHandle(connect);
  WinHttpCloseHandle(session);

  return parse_auth_response(utf8_to_wide(response_utf8), http_status);
}

std::wstring ApiClient::escape_json(std::wstring_view input) {
  std::wstring result;
  result.reserve(input.size());

  for (const wchar_t ch : input) {
    switch (ch) {
      case L'\\':
        result += L"\\\\";
        break;
      case L'"':
        result += L"\\\"";
        break;
      case L'\n':
        result += L"\\n";
        break;
      case L'\r':
        result += L"\\r";
        break;
      case L'\t':
        result += L"\\t";
        break;
      default:
        result += ch;
        break;
    }
  }

  return result;
}

AuthResponse ApiClient::parse_auth_response(const std::wstring& body, unsigned long http_status) {
  const std::string json = wide_to_utf8(body);

  AuthResponse result{};
  result.success = extract_bool_field(json, "success", http_status >= 200 && http_status < 300);
  result.subscription_status = extract_string_field(json, "subscriptionStatus", L"none");
  result.subscription_active = extract_bool_field(json, "subscriptionActive", result.subscription_status == L"active");
  result.subscription_until = extract_string_field(json, "subscriptionUntil", L"");
  result.message = extract_string_field(json, "message", L"No message");
  if (result.message == L"No message" && (http_status < 200 || http_status >= 300)) {
    result.message = L"HTTP " + std::to_wstring(http_status) + L" (non-JSON or unexpected response)";
  }
  result.http_status = http_status;
  result.raw_response = body;
  return result;
}

}  // namespace sakura::network
