#pragma once

#include "MathTypes.h"

#include <cstdint>
#include <string>
#include <vector>

namespace pv::convert_detail {

// Triangle mesh in one flat vertex list. normals/uvs are either empty or the same size as positions.
// UVs follow glTF: v = 0 is the top of the image. OBJ and PLY readers and writers flip v.
struct FlatMesh {
    std::vector<Vec3> positions;
    std::vector<Vec3> normals;
    std::vector<Vec2> uvs;
    std::vector<uint32_t> indices; // triangles, 3 per face
    bool hasNormals = false;
    bool hasUVs = false;
};

bool readFileBytes(const std::string& path, std::vector<char>& out, std::string& err);

bool readObj(const std::string& path, FlatMesh& out, std::string& err);
bool readStl(const std::string& path, FlatMesh& out, std::string& err);
bool readPly(const std::string& path, FlatMesh& out, std::string& err);

bool writeObj(const std::string& path, const FlatMesh& mesh, std::string& err);
bool writeStl(const std::string& path, const FlatMesh& mesh, std::string& err);
bool writePly(const std::string& path, const FlatMesh& mesh, std::string& err);
bool writeGlb(const std::string& path, const FlatMesh& mesh, std::string& err);

} // namespace pv::convert_detail
