#pragma once

#include "pv_core.h"

#include <cstdint>
#include <string>
#include <vector>

namespace pv {

struct FileProbeResult {
    PvStatus status = PV_STATUS_INVALID_ARGUMENT;
    PvModelFormat format = PV_FORMAT_UNKNOWN;
    uint64_t fileSizeBytes = 0;
    uint32_t expectedTrianglesHint = 0;
    bool isSupported = false;
    std::string canonicalPath;
    std::string formatLabel;
    std::string message;
};

// Safe RAII wrapper over the Rust pv_core C ABI.
class CoreBridge {
public:
    static std::string version();
    static FileProbeResult probeFile(const std::string& utf8Path);
    static uint64_t nextGeneration();
    static uint64_t currentGeneration();
    static void addRecentFile(const std::string& utf8Path);
    static void clearRecentFiles();
    static std::vector<std::string> recentFiles();
    static std::string formatBytes(uint64_t bytes);
    static std::string resolveRelativePath(const std::string& baseDir, const std::string& relative);
};

} // namespace pv
