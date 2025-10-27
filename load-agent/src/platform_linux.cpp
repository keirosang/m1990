#ifndef _WIN32

#include "agent/platform.h"

#include <limits.h>
#include <unistd.h>

#include <filesystem>
#include <string>

namespace agent {

std::string getExecutableDirectory() {
  char buffer[PATH_MAX] = {0};
  ssize_t len = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
  if (len <= 0) {
    return std::filesystem::current_path().string();
  }
  std::filesystem::path path(std::string(buffer, static_cast<std::size_t>(len)));
  return path.parent_path().string();
}

std::string getHostname() {
  char buffer[256] = {0};
  if (gethostname(buffer, sizeof(buffer)) == 0) {
    buffer[sizeof(buffer) - 1] = '\0';
    return std::string(buffer);
  }
  return "unknown-host";
}

std::string getOsName() { return "linux"; }

}  // namespace agent

#endif  // _WIN32
