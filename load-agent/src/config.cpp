#include "agent/config.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>

namespace agent {

namespace {
std::vector<std::string> defaultDiskExcludes() {
  return {"tmpfs",       "devtmpfs", "proc",   "sysfs",        "overlay",
          "squashfs",    "cgroup",   "cgroup2", "autofs",       "debugfs",
          "fusectl",     "mqueue",   "shm"};
}

std::string toLower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return value;
}
}  // namespace

Config defaultConfig() {
  Config config;
  config.serverUrl = "";
  config.authToken = "";
  config.intervalSeconds = 10;
  config.hostId = "";
  config.verifyTLS = true;
  config.diskInclude.clear();
  config.diskExcludeTypes = defaultDiskExcludes();
  config.logLevel = LogLevel::Info;
  return config;
}

bool loadConfigFromFile(const std::string& path, Config& config, std::string& error) {
  config = defaultConfig();

  std::ifstream stream(path);
  if (!stream) {
    std::ostringstream oss;
    oss << "Unable to open config file: " << path;
    error = oss.str();
    return false;
  }

  nlohmann::json json;
  try {
    stream >> json;
  } catch (const std::exception& ex) {
    std::ostringstream oss;
    oss << "Failed to parse config JSON: " << ex.what();
    error = oss.str();
    return false;
  }

  if (auto it = json.find("serverUrl"); it != json.end() && it->is_string()) {
    config.serverUrl = it->get<std::string>();
  }

  if (auto it = json.find("authToken"); it != json.end() && it->is_string()) {
    config.authToken = it->get<std::string>();
  }

  if (auto it = json.find("intervalSeconds"); it != json.end()) {
    if (it->is_number_integer()) {
      config.intervalSeconds = static_cast<int>(it->get<int64_t>());
    } else if (it->is_number_float()) {
      config.intervalSeconds = static_cast<int>(it->get<double>());
    }
  }

  if (auto it = json.find("hostId"); it != json.end() && it->is_string()) {
    config.hostId = it->get<std::string>();
  }

  if (auto it = json.find("verifyTLS"); it != json.end() && it->is_boolean()) {
    config.verifyTLS = it->get<bool>();
  }

  if (auto it = json.find("diskInclude"); it != json.end() && it->is_array()) {
    config.diskInclude.clear();
    for (const auto& entry : *it) {
      if (entry.is_string()) {
        config.diskInclude.push_back(entry.get<std::string>());
      }
    }
  }

  if (auto it = json.find("diskExcludeTypes"); it != json.end() && it->is_array()) {
    config.diskExcludeTypes.clear();
    for (const auto& entry : *it) {
      if (entry.is_string()) {
        config.diskExcludeTypes.push_back(toLower(entry.get<std::string>()));
      }
    }
  }

  if (auto it = json.find("logLevel"); it != json.end() && it->is_string()) {
    LogLevel parsed;
    auto value = it->get<std::string>();
    if (!parseLogLevel(value, parsed)) {
      std::ostringstream oss;
      oss << "Invalid logLevel in config: " << value;
      error = oss.str();
      return false;
    }
    config.logLevel = parsed;
  }

  if (config.intervalSeconds < 2) {
    config.intervalSeconds = 2;
  }

  return true;
}

}  // namespace agent
