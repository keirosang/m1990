#include "agent/log.h"

#include <atomic>
#include <chrono>
#include <cctype>
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>

namespace agent {

namespace {
std::atomic<LogLevel> g_logLevel{LogLevel::Info};
std::mutex g_logMutex;

std::string toLower(const std::string& value) {
  std::string result = value;
  std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return result;
}

const char* labelForLevel(LogLevel level) {
  switch (level) {
    case LogLevel::Info:
      return "INFO";
    case LogLevel::Warn:
      return "WARN";
    case LogLevel::Error:
      return "ERROR";
  }
  return "INFO";
}
}

void setLogLevel(LogLevel level) { g_logLevel.store(level); }

LogLevel getLogLevel() { return g_logLevel.load(); }

void logMessage(LogLevel level, const std::string& message) {
  if (static_cast<int>(level) < static_cast<int>(g_logLevel.load())) {
    return;
  }

  std::lock_guard<std::mutex> lock(g_logMutex);

  auto now = std::chrono::system_clock::now();
  auto tt = std::chrono::system_clock::to_time_t(now);
  std::tm tm{};
#ifdef _WIN32
  localtime_s(&tm, &tt);
#else
  localtime_r(&tt, &tm);
#endif

  std::ostringstream oss;
  oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");

  std::cout << oss.str() << " [" << labelForLevel(level) << "] " << message
            << std::endl;
}

void logInfo(const std::string& message) { logMessage(LogLevel::Info, message); }

void logWarn(const std::string& message) { logMessage(LogLevel::Warn, message); }

void logError(const std::string& message) {
  logMessage(LogLevel::Error, message);
}

std::string logLevelToString(LogLevel level) {
  switch (level) {
    case LogLevel::Info:
      return "info";
    case LogLevel::Warn:
      return "warn";
    case LogLevel::Error:
      return "error";
  }
  return "info";
}

bool parseLogLevel(const std::string& value, LogLevel& levelOut) {
  auto lowered = toLower(value);
  if (lowered == "info") {
    levelOut = LogLevel::Info;
    return true;
  }
  if (lowered == "warn" || lowered == "warning") {
    levelOut = LogLevel::Warn;
    return true;
  }
  if (lowered == "error") {
    levelOut = LogLevel::Error;
    return true;
  }
  return false;
}

}  // namespace agent
