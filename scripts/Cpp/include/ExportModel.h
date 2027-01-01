#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// Writers for the formats Assimp can read but not write. They keep triangles, normals, UVs,
// material colours and diffuse textures (as far as the format stores them), not animation.
namespace pv::convert_detail {

struct ExportVec {
    float x = 0, y = 0, z = 0;
};

struct ExportPart {
    std::vector<ExportVec> positions;
    std::vector<ExportVec> normals;  // same size as positions
    std::vector<ExportVec> uvs;      // same size as positions; v = 0 at the bottom; z unused
    std::vector<uint32_t> indices;   // triangles, counter-clockwise seen from outside, Y-up
    float r = 0.8f, g = 0.8f, b = 0.8f;
    std::string texture;             // relative path of the diffuse image, may be empty
};

struct ExportModel {
    std::vector<ExportPart> parts;
};

bool isExtraOutput(const std::string& lowerExt);

// Writes `model` to `file`. Formats made of several files put the others beside it,
// named after the file's stem.
bool writeExtra(const std::string& lowerExt, const std::filesystem::path& file, const ExportModel& model,
                std::string& err);

} // namespace pv::convert_detail
