#include "CoreBridge.h"

namespace pv {

namespace {
std::string takeRustString(char* ptr) {
    if (!ptr) return {};
    std::string result(ptr);
    pv_string_free(ptr);
    return result;
}
} // namespace

std::string CoreBridge::version() {
    const char* ver = pv_core_version();
    return ver ? std::string(ver) : std::string("unknown");
}

FileProbeResult CoreBridge::probeFile(const std::string& utf8Path) {
    PvFileProbe raw = pv_probe_file(utf8Path.c_str());
    FileProbeResult out;
    out.status = raw.status;
    out.format = raw.format;
    out.fileSizeBytes = raw.file_size_bytes;
    out.expectedTrianglesHint = raw.expected_triangles_hint;
    out.isSupported = (raw.is_supported != 0);
    if (raw.canonical_path) out.canonicalPath = raw.canonical_path;
    if (raw.format_label) out.formatLabel = raw.format_label;
    if (raw.message) out.message = raw.message;
    pv_file_probe_free(&raw);
    return out;
}

uint64_t CoreBridge::nextGeneration() {
    return pv_generation_next();
}

uint64_t CoreBridge::currentGeneration() {
    return pv_generation_current();
}

void CoreBridge::addRecentFile(const std::string& utf8Path) {
    pv_recent_add(utf8Path.c_str());
}

void CoreBridge::clearRecentFiles() {
    pv_recent_clear();
}

std::vector<std::string> CoreBridge::recentFiles() {
    const size_t n = pv_recent_count();
    std::vector<std::string> out;
    out.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        out.push_back(takeRustString(pv_recent_get(i)));
    }
    return out;
}

std::string CoreBridge::formatBytes(uint64_t bytes) {
    return takeRustString(pv_format_bytes(bytes));
}

std::string CoreBridge::resolveRelativePath(const std::string& baseDir, const std::string& relative) {
    return takeRustString(pv_resolve_relative_path(baseDir.c_str(), relative.c_str()));
}

} // namespace pv
