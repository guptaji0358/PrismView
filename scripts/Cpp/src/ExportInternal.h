#pragma once

#include "ExportModel.h"

#include <cmath>
#include <cstring>
#include <fstream>
#include <locale>
#include <sstream>

namespace pv::convert_detail {

// Text output that never uses the user's decimal separator.
inline std::ostringstream textStream() {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out.precision(9);
    return out;
}

inline bool saveBytes(const std::filesystem::path& file, const std::string& bytes, std::string& err) {
    std::ofstream out(file, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    out.close();
    if (!out) err = "Could not write " + file.u8string();
    return static_cast<bool>(out);
}

// Axis changes. Each is a rotation, so triangle winding is unchanged.
inline ExportVec toZUp(const ExportVec& v) { return {v.x, -v.z, v.y}; }
inline ExportVec mirrorZ(const ExportVec& v) { return {v.x, v.y, -v.z}; } // a mirror: flip winding too

bool writeTextExtra(const std::string& ext, const std::filesystem::path& file, const ExportModel& model,
                    std::string& err);

bool writeSceneExtra(const std::string& ext, const std::filesystem::path& file, const ExportModel& model,
                     std::string& err);

} // namespace pv::convert_detail
