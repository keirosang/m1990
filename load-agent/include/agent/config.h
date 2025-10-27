#pragma once

#include <string>
#include <vector>

#include "agent/log.h"

namespace agent {

struct Config {
  std::string serverUrl;
  std::string authToken;
  int intervalSeconds;
  std::string hostId;
  bool verifyTLS;
  std::vector<std::string> diskInclude;
  std::vector<std::string> diskExcludeTypes;
  LogLevel logLevel;
};

Config defaultConfig();
bool loadConfigFromFile(const std::string& path, Config& config, std::string& error);

}  // namespace agent
