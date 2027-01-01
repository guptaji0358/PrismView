#pragma once

#include "ExportInternal.h"

#include <algorithm>
#include <cstdint>

namespace pv::convert_detail {

// Little-endian byte buffer for the binary formats.
struct Bytes {
    std::string data;
    template <class T>
    void put(T value) { data.append(reinterpret_cast<const char*>(&value), sizeof(value)); }
    void u8(unsigned v) { put(static_cast<uint8_t>(v)); }
    void u16(size_t v) { put(static_cast<uint16_t>(v)); }
    void u32(size_t v) { put(static_cast<uint32_t>(v)); }
    void f32(float v) { put(v); }
    void vec(const ExportVec& v) { f32(v.x); f32(v.y); f32(v.z); }
    // A fixed-size, zero-padded name field.
    void name(const std::string& text, size_t size) {
        const size_t used = std::min(text.size(), size - 1);
        data.append(text, 0, used);
        data.append(size - used, '\0');
    }
    template <class T>
    void patch(size_t at, T value) { std::memcpy(&data[at], &value, sizeof(value)); }
};

// All parts as one, for formats with a single mesh. Material and texture come from the first part.
inline ExportPart mergeParts(const ExportModel& model) {
    ExportPart all;
    for (const ExportPart& p : model.parts) {
        const auto base = static_cast<uint32_t>(all.positions.size());
        all.positions.insert(all.positions.end(), p.positions.begin(), p.positions.end());
        all.normals.insert(all.normals.end(), p.normals.begin(), p.normals.end());
        all.uvs.insert(all.uvs.end(), p.uvs.begin(), p.uvs.end());
        for (const uint32_t i : p.indices) all.indices.push_back(base + i);
    }
    if (!model.parts.empty()) {
        all.r = model.parts[0].r;
        all.g = model.parts[0].g;
        all.b = model.parts[0].b;
        all.texture = model.parts[0].texture;
    }
    return all;
}

inline bool fitsLimit(size_t count, size_t limit, const char* what, std::string& err) {
    if (count <= limit) return true;
    err = "The model has " + std::to_string(count) + " " + what + "; this format holds at most " +
          std::to_string(limit) + ". Choose another format.";
    return false;
}

bool writeBinaryExtra(const std::string& ext, const std::filesystem::path& file, const ExportModel& model,
                      std::string& err);

bool writeChunkExtra(const std::string& ext, const std::filesystem::path& file, const ExportModel& model,
                     std::string& err);

bool writeMiscExtra(const std::string& ext, const std::filesystem::path& file, const ExportModel& model,
                    std::string& err);

bool writeTerrainExtra(const std::string& ext, const std::filesystem::path& file, const ExportModel& model,
                       std::string& err);
bool writeIfc(const std::filesystem::path& file, const ExportModel& model, std::string& err);

} // namespace pv::convert_detail
