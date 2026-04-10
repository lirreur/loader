#include "system/hwid.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <intrin.h>

#include <array>
#include <iomanip>
#include <sstream>
#include <string>

namespace {

std::wstring to_hex_string(unsigned int value) {
  std::wstringstream stream;
  stream << std::hex << std::uppercase << std::setw(8) << std::setfill(L'0') << value;
  return stream.str();
}

}  // namespace

namespace sakura::system {

std::wstring HwidProvider::get_hwid() {
  return get_cpu_id() + L"-" + get_volume_serial();
}

std::wstring HwidProvider::get_cpu_id() {
  std::array<int, 4> cpu_info{};
  __cpuid(cpu_info.data(), 0x1);

  const auto eax = static_cast<unsigned int>(cpu_info[0]);
  const auto ebx = static_cast<unsigned int>(cpu_info[1]);
  const auto ecx = static_cast<unsigned int>(cpu_info[2]);
  const auto edx = static_cast<unsigned int>(cpu_info[3]);

  return to_hex_string(eax) + to_hex_string(ebx) + to_hex_string(ecx) + to_hex_string(edx);
}

std::wstring HwidProvider::get_volume_serial() {
  DWORD serial_number = 0;
  if (!GetVolumeInformationW(L"C:\\", nullptr, 0, &serial_number, nullptr, nullptr, nullptr, 0)) {
    return L"00000000";
  }
  return to_hex_string(serial_number);
}

}  // namespace sakura::system
