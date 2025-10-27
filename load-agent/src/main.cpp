#include "agent/base64.h"
#include "agent/config.h"
#include "agent/http_client.h"
#include "agent/log.h"
#include "agent/metrics.h"
#include "agent/platform.h"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>

#include <nlohmann/json.hpp>

namespace {
std::string resolveConfigPath(const std::string& executableDir) {
  const char* overridePath = std::getenv("METRICS_CONFIG");
  if (overridePath && std::strlen(overridePath) > 0) {
    return std::string(overridePath);
  }

  std::filesystem::path path(executableDir);
  path /= "config.json";
  return path.string();
}

std::int64_t currentEpochSeconds() {
  auto now = std::chrono::system_clock::now();
  return std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
}

void sleepUntilNextInterval(const std::chrono::steady_clock::time_point& start,
                            int intervalSeconds) {
  auto elapsed = std::chrono::steady_clock::now() - start;
  auto interval = std::chrono::seconds(intervalSeconds);
  if (elapsed < interval) {
    std::this_thread::sleep_for(interval - elapsed);
  }
}
}  // namespace

int main(int argc, char* argv[]) {
  (void)argc;
  (void)argv;

  std::string executableDir = agent::getExecutableDirectory();
  std::string configPath = resolveConfigPath(executableDir);

  agent::Config config;
  std::string configError;
  if (!agent::loadConfigFromFile(configPath, config, configError)) {
    agent::logError("Failed to load config: " + configError);
    return 1;
  }

  agent::setLogLevel(config.logLevel);
  agent::logInfo("Loaded configuration from " + configPath);

  if (config.serverUrl.empty()) {
    agent::logError("serverUrl must be specified in configuration");
    return 1;
  }

  if (config.intervalSeconds < 2) {
    config.intervalSeconds = 2;
  }

  std::string hostId = config.hostId;
  if (hostId.empty()) {
    hostId = agent::getHostname();
  }

  std::unique_ptr<agent::HttpClient> httpClient = agent::createHttpClient();
  if (!httpClient) {
    agent::logError("Failed to initialise HTTP client");
    return 1;
  }
  const std::string osName = agent::getOsName();

  const int maxRetries = 5;

  agent::logInfo("Agent started for host " + hostId + " targeting " + config.serverUrl);

  while (true) {
    auto iterationStart = std::chrono::steady_clock::now();

    agent::Metrics metrics;
    std::string metricsError;
    if (!agent::collectMetrics(config, metrics, metricsError)) {
      agent::logWarn("Failed to collect metrics: " + metricsError);
      sleepUntilNextInterval(iterationStart, config.intervalSeconds);
      continue;
    }

    nlohmann::json metricsJson;
    metricsJson["hostId"] = hostId;
    metricsJson["os"] = osName;
    metricsJson["timestamp"] = currentEpochSeconds();
    metricsJson["cpuUsage"] = metrics.cpuUsage;
    metricsJson["memUsedBytes"] = metrics.memUsedBytes;
    metricsJson["memUsage"] = metrics.memUsage;

    nlohmann::json disks = nlohmann::json::array();
    for (const auto& disk : metrics.disks) {
      nlohmann::json entry;
      entry["name"] = disk.name;
      entry["totalBytes"] = disk.totalBytes;
      entry["usedBytes"] = disk.usedBytes;
      entry["usage"] = disk.usage;
      disks.push_back(entry);
    }
    metricsJson["disks"] = disks;

    std::string metricsPayload = metricsJson.dump();
    std::string encoded = agent::base64Encode(metricsPayload);

    nlohmann::json requestBody;
    requestBody["data"] = encoded;
    std::string requestString = requestBody.dump();

    bool sent = false;
    std::string httpError;
    int backoff = 1;

    for (int attempt = 0; attempt <= maxRetries; ++attempt) {
      httpError.clear();
      if (httpClient->postJson(config.serverUrl, requestString, config.authToken, config.verifyTLS,
                               httpError)) {
        sent = true;
        break;
      }

      agent::logWarn("Failed to send metrics (attempt " + std::to_string(attempt + 1) +
                     "): " + httpError);
      if (attempt < maxRetries) {
        agent::logInfo("Retrying in " + std::to_string(backoff) + " seconds");
        std::this_thread::sleep_for(std::chrono::seconds(backoff));
        backoff *= 2;
      }
    }

    if (!sent) {
      agent::logError("Giving up after retries due to: " + httpError);
    } else {
      agent::logInfo("Metrics sent successfully");
    }

    sleepUntilNextInterval(iterationStart, config.intervalSeconds);
  }

  return 0;
}
