#pragma once

#include <string>

namespace agent {

enum class LogLevel {
  Info = 0,
  Warn = 1,
  Error = 2
};

void setLogLevel(LogLevel level);
LogLevel getLogLevel();
void logMessage(LogLevel level, const std::string& message);
void logInfo(const std::string& message);
void logWarn(const std::string& message);
void logError(const std::string& message);
std::string logLevelToString(LogLevel level);
bool parseLogLevel(const std::string& value, LogLevel& levelOut);

}  // namespace agent
