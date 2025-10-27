#ifndef _WIN32

#include "agent/metrics.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

#include <mntent.h>
#include <sys/statvfs.h>

namespace agent {
namespace detail {

namespace {
std::string toLower(const std::string& value) {
  std::string result = value;
  std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return result;
}

bool shouldExcludeType(const std::string& type,
                       const std::unordered_set<std::string>& excluded) {
  auto lowered = toLower(type);
  if (excluded.find(lowered) != excluded.end()) {
    return true;
  }
  // Handle patterns like cgroup* by checking prefixes in the exclude list.
  for (const auto& item : excluded) {
    if (!item.empty() && item.back() == '*' && lowered.rfind(item.substr(0, item.size() - 1), 0) == 0) {
      return true;
    }
  }
  return false;
}

std::unordered_set<std::string> toLowerSet(const std::vector<std::string>& items) {
  std::unordered_set<std::string> set;
  for (const auto& item : items) {
    set.insert(toLower(item));
  }
  return set;
}

}  // namespace

bool readCpuTimes(CpuTimes& times, std::string& error) {
  std::ifstream file("/proc/stat");
  if (!file) {
    error = "Unable to open /proc/stat";
    return false;
  }

  std::string line;
  if (!std::getline(file, line)) {
    error = "Unable to read from /proc/stat";
    return false;
  }

  std::istringstream iss(line);
  std::string label;
  iss >> label;
  if (label != "cpu") {
    error = "Unexpected /proc/stat format";
    return false;
  }

  std::uint64_t numbers[10] = {0};
  for (int i = 0; i < 10 && iss; ++i) {
    iss >> numbers[i];
  }

  std::uint64_t idle = numbers[3] + numbers[4];
  std::uint64_t total = 0;
  for (int i = 0; i < 10; ++i) {
    total += numbers[i];
  }

  times.idle = idle;
  times.total = total;
  return true;
}

bool readMemoryInfo(MemoryInfo& info, std::string& error) {
  std::ifstream file("/proc/meminfo");
  if (!file) {
    error = "Unable to open /proc/meminfo";
    return false;
  }

  std::uint64_t memTotal = 0;
  std::uint64_t memAvailable = 0;
  std::string key;
  std::uint64_t value = 0;

  while (file >> key >> value) {
    if (key == "MemTotal:") {
      memTotal = value * 1024;  // kB to bytes
    } else if (key == "MemAvailable:") {
      memAvailable = value * 1024;  // kB to bytes
      break;
    }
    // Consume rest of the line
    file.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
  }

  if (memTotal == 0) {
    error = "Unable to parse MemTotal from /proc/meminfo";
    return false;
  }

  info.totalBytes = memTotal;
  info.availableBytes = memAvailable;
  return true;
}

bool readDisks(const Config& config,
               std::vector<DiskUsage>& disks,
               std::string& error) {
  FILE* mounts = setmntent("/proc/mounts", "r");
  if (!mounts) {
    error = std::string("Unable to open /proc/mounts: ") + std::strerror(errno);
    return false;
  }

  std::unordered_set<std::string> includeSet;
  if (!config.diskInclude.empty()) {
    includeSet.insert(config.diskInclude.begin(), config.diskInclude.end());
  }

  std::unordered_set<std::string> excludeTypes = toLowerSet(config.diskExcludeTypes);

  std::unordered_set<std::string> seen;

  struct mntent* ent = nullptr;
  while ((ent = getmntent(mounts)) != nullptr) {
    if (!ent->mnt_dir || !ent->mnt_type) {
      continue;
    }

    std::string mountPoint(ent->mnt_dir);
    std::string type(ent->mnt_type);

    if (!includeSet.empty() && includeSet.find(mountPoint) == includeSet.end()) {
      continue;
    }

    if (shouldExcludeType(type, excludeTypes)) {
      continue;
    }

    if (!seen.insert(mountPoint).second) {
      continue;
    }

    struct statvfs stats {};
    if (statvfs(ent->mnt_dir, &stats) != 0) {
      continue;
    }

    std::uint64_t total = static_cast<std::uint64_t>(stats.f_blocks) * stats.f_frsize;
    std::uint64_t freeBlocks = static_cast<std::uint64_t>(stats.f_bfree) * stats.f_frsize;

    if (total == 0) {
      continue;
    }

    std::uint64_t used = total > freeBlocks ? (total - freeBlocks) : 0;
    double usage = static_cast<double>(used) / static_cast<double>(total);
    usage = std::clamp(usage, 0.0, 1.0);

    DiskUsage disk;
    disk.name = mountPoint;
    disk.totalBytes = total;
    disk.usedBytes = used;
    disk.usage = usage;
    disks.push_back(std::move(disk));
  }

  endmntent(mounts);
  return true;
}

}  // namespace detail
}  // namespace agent

#endif  // _WIN32
