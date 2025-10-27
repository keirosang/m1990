#include "agent/metrics.h"

#include <algorithm>
#include <chrono>
#include <thread>

namespace agent {

bool collectMetrics(const Config& config, Metrics& metrics, std::string& error) {
  detail::CpuTimes first{};
  if (!detail::readCpuTimes(first, error)) {
    return false;
  }

  std::this_thread::sleep_for(std::chrono::seconds(1));

  detail::CpuTimes second{};
  if (!detail::readCpuTimes(second, error)) {
    return false;
  }

  std::uint64_t totalDelta = 0;
  std::uint64_t idleDelta = 0;
  if (second.total >= first.total) {
    totalDelta = second.total - first.total;
  }
  if (second.idle >= first.idle) {
    idleDelta = second.idle - first.idle;
  }

  double cpuUsage = 0.0;
  if (totalDelta > 0 && idleDelta <= totalDelta) {
    cpuUsage = 1.0 - (static_cast<double>(idleDelta) / static_cast<double>(totalDelta));
    cpuUsage = std::clamp(cpuUsage, 0.0, 1.0);
  }

  detail::MemoryInfo memoryInfo{};
  if (!detail::readMemoryInfo(memoryInfo, error)) {
    return false;
  }

  std::uint64_t usedMemory = 0;
  if (memoryInfo.totalBytes >= memoryInfo.availableBytes) {
    usedMemory = memoryInfo.totalBytes - memoryInfo.availableBytes;
  }

  double memUsage = 0.0;
  if (memoryInfo.totalBytes > 0) {
    memUsage = static_cast<double>(usedMemory) /
               static_cast<double>(memoryInfo.totalBytes);
    memUsage = std::clamp(memUsage, 0.0, 1.0);
  }

  std::vector<DiskUsage> disks;
  if (!detail::readDisks(config, disks, error)) {
    return false;
  }

  metrics.cpuUsage = cpuUsage;
  metrics.memUsedBytes = usedMemory;
  metrics.memUsage = memUsage;
  metrics.disks = std::move(disks);

  return true;
}

}  // namespace agent
