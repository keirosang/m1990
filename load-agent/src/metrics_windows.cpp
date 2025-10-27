#ifdef _WIN32

#include "agent/metrics.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cwchar>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

namespace agent {
namespace detail {

namespace {
std::string wideToUtf8(const std::wstring& input) {
  if (input.empty()) {
    return std::string();
  }
  int required = WideCharToMultiByte(CP_UTF8, 0, input.c_str(), static_cast<int>(input.size()), nullptr, 0, nullptr, nullptr);
  if (required <= 0) {
    return std::string();
  }
  std::string output(static_cast<std::size_t>(required), '\0');
  WideCharToMultiByte(CP_UTF8, 0, input.c_str(), static_cast<int>(input.size()), output.data(), required, nullptr, nullptr);
  return output;
}

std::string formatSystemError(const std::string& prefix) {
  DWORD code = GetLastError();
  LPWSTR buffer = nullptr;
  DWORD size = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                                  FORMAT_MESSAGE_IGNORE_INSERTS,
                              nullptr, code, 0, reinterpret_cast<LPWSTR>(&buffer), 0, nullptr);
  std::ostringstream oss;
  oss << prefix << " (code " << code << ")";
  if (size && buffer) {
    std::wstring message(buffer, size);
    LocalFree(buffer);
    while (!message.empty() && (message.back() == L'\r' || message.back() == L'\n' || message.back() == L' ')) {
      message.pop_back();
    }
    oss << ": " << wideToUtf8(message);
  }
  return oss.str();
}

std::unordered_set<std::string> normaliseIncludes(const std::vector<std::string>& includes) {
  std::unordered_set<std::string> result;
  for (auto include : includes) {
    std::transform(include.begin(), include.end(), include.begin(), [](unsigned char c) {
      return static_cast<char>(std::toupper(c));
    });
    while (!include.empty() && (include.back() == '\\' || include.back() == '/')) {
      include.pop_back();
    }
    result.insert(include);
  }
  return result;
}

}  // namespace

bool readCpuTimes(CpuTimes& times, std::string& error) {
  FILETIME idle{}, kernel{}, user{};
  if (!GetSystemTimes(&idle, &kernel, &user)) {
    error = formatSystemError("GetSystemTimes failed");
    return false;
  }

  ULARGE_INTEGER idleValue{};
  idleValue.LowPart = idle.dwLowDateTime;
  idleValue.HighPart = idle.dwHighDateTime;

  ULARGE_INTEGER kernelValue{};
  kernelValue.LowPart = kernel.dwLowDateTime;
  kernelValue.HighPart = kernel.dwHighDateTime;

  ULARGE_INTEGER userValue{};
  userValue.LowPart = user.dwLowDateTime;
  userValue.HighPart = user.dwHighDateTime;

  times.idle = idleValue.QuadPart;
  times.total = kernelValue.QuadPart + userValue.QuadPart;
  return true;
}

bool readMemoryInfo(MemoryInfo& info, std::string& error) {
  MEMORYSTATUSEX status{};
  status.dwLength = sizeof(status);
  if (!GlobalMemoryStatusEx(&status)) {
    error = formatSystemError("GlobalMemoryStatusEx failed");
    return false;
  }

  info.totalBytes = status.ullTotalPhys;
  info.availableBytes = status.ullAvailPhys;
  return true;
}

bool readDisks(const Config& config,
               std::vector<DiskUsage>& disks,
               std::string& /*error*/) {
  DWORD bufferLength = GetLogicalDriveStringsW(0, nullptr);
  if (bufferLength == 0) {
    return true;
  }

  std::vector<wchar_t> buffer(bufferLength + 1, L'\0');
  if (GetLogicalDriveStringsW(bufferLength, buffer.data()) == 0) {
    return true;
  }

  std::unordered_set<std::string> includeSet = normaliseIncludes(config.diskInclude);

  for (wchar_t* ptr = buffer.data(); ptr && *ptr != L'\0'; ptr += wcslen(ptr) + 1) {
    std::wstring drive(ptr);
    if (drive.empty()) {
      continue;
    }

    UINT driveType = GetDriveTypeW(drive.c_str());
    if (driveType != DRIVE_FIXED) {
      continue;
    }

    std::wstring normalised = drive;
    if (!normalised.empty() && normalised.back() == L'\\') {
      normalised.pop_back();
    }

    std::string name = wideToUtf8(normalised);
    std::string includeKey = name;
    std::transform(includeKey.begin(), includeKey.end(), includeKey.begin(), [](unsigned char c) {
      return static_cast<char>(std::toupper(c));
    });

    if (!includeSet.empty() && includeSet.find(includeKey) == includeSet.end()) {
      continue;
    }

    ULARGE_INTEGER freeBytesAvailable{};
    ULARGE_INTEGER totalNumberOfBytes{};
    ULARGE_INTEGER totalNumberOfFreeBytes{};

    if (!GetDiskFreeSpaceExW(drive.c_str(), &freeBytesAvailable, &totalNumberOfBytes,
                             &totalNumberOfFreeBytes)) {
      continue;
    }

    std::uint64_t total = totalNumberOfBytes.QuadPart;
    if (total == 0) {
      continue;
    }

    std::uint64_t freeBytes = totalNumberOfFreeBytes.QuadPart;
    std::uint64_t used = total > freeBytes ? (total - freeBytes) : 0;
    double usage = static_cast<double>(used) / static_cast<double>(total);
    usage = std::clamp(usage, 0.0, 1.0);

    DiskUsage disk;
    disk.name = name;
    disk.totalBytes = total;
    disk.usedBytes = used;
    disk.usage = usage;
    disks.push_back(std::move(disk));
  }

  return true;
}

}  // namespace detail
}  // namespace agent

#endif  // _WIN32
