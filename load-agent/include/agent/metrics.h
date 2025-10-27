#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "agent/config.h"

namespace agent {

struct DiskUsage {
  std::string name;
  std::uint64_t totalBytes;
  std::uint64_t usedBytes;
  double usage;
};

struct Metrics {
  double cpuUsage;
  std::uint64_t memUsedBytes;
  double memUsage;
  std::vector<DiskUsage> disks;
};

bool collectMetrics(const Config& config, Metrics& metrics, std::string& error);

namespace detail {
struct CpuTimes {
  std::uint64_t idle;
  std::uint64_t total;
};

struct MemoryInfo {
  std::uint64_t totalBytes;
  std::uint64_t availableBytes;
};

bool readCpuTimes(CpuTimes& times, std::string& error);
bool readMemoryInfo(MemoryInfo& info, std::string& error);
bool readDisks(const Config& config,
               std::vector<DiskUsage>& disks,
               std::string& error);
}  // namespace detail

}  // namespace agent
