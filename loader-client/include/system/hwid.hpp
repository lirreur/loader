#pragma once

#include <string>

namespace sakura::system {

class HwidProvider {
 public:
  [[nodiscard]] static std::wstring get_hwid();
  [[nodiscard]] static std::wstring get_cpu_id();
  [[nodiscard]] static std::wstring get_volume_serial();
};

}  // namespace sakura::system
