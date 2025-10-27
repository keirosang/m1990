#ifdef _WIN32

#include "agent/platform.h"

#include <windows.h>

#include <filesystem>
#include <string>
#include <vector>

namespace agent {

namespace {
std::string wideToUtf8(const std::wstring& input) {
  if (input.empty()) {
    return std::string();
  }
  int required = WideCharToMultiByte(CP_UTF8, 0, input.c_str(), static_cast<int>(input.size()), nullptr, 0,
                                     nullptr, nullptr);
  if (required <= 0) {
    return std::string();
  }
  std::string output(static_cast<std::size_t>(required), '\0');
  WideCharToMultiByte(CP_UTF8, 0, input.c_str(), static_cast<int>(input.size()), output.data(), required,
                      nullptr, nullptr);
  return output;
}
}

std::string getExecutableDirectory() {
  std::wstring buffer(MAX_PATH, L'\0');

  DWORD length = 0;
  while (true) {
    length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length == 0) {
      return std::filesystem::current_path().u8string();
    }
    if (length < static_cast<DWORD>(buffer.size())) {
      buffer.resize(length);
      break;
    }
    buffer.resize(buffer.size() * 2);
  }

  std::filesystem::path path(buffer);
  return path.parent_path().u8string();
}

std::string getHostname() {
  wchar_t buffer[256];
  DWORD size = static_cast<DWORD>(sizeof(buffer) / sizeof(buffer[0]));
  if (GetComputerNameW(buffer, &size)) {
    return wideToUtf8(std::wstring(buffer, size));
  }
  return "unknown-host";
}

std::string getOsName() { return "windows"; }

}  // namespace agent

#endif  // _WIN32
