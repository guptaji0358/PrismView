#include "MeshConverterInternal.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>

namespace fs = std::filesystem;

namespace pv::convert_detail {

namespace {

void appendPadded(std::string& bytes, const void* src, size_t n) {
    const char* c = static_cast<const char*>(src);
    bytes.append(c, n);
}

} // namespace

// Writes a single-mesh binary glTF 2.0 (.glb) file: indices, positions, optional normals and UVs.
bool writeGlb(const std::string& path, const FlatMesh& mesh, std::string& err) {
    if (mesh.indices.empty() || mesh.positions.empty()) {
        err = "Nothing to write: mesh has no triangles";
        return false;
    }

    // Position bounds are required by the glTF spec for POSITION accessors.
    Vec3 mn{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    Vec3 mx{-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};
    for (const Vec3& p : mesh.positions) {
        mn = {std::min(mn.x, p.x), std::min(mn.y, p.y), std::min(mn.z, p.z)};
        mx = {std::max(mx.x, p.x), std::max(mx.y, p.y), std::max(mx.z, p.z)};
    }

    // Binary buffer: indices, positions, normals, uvs (each block is 4-byte aligned by construction).
    std::string bin;
    const size_t idxBytes = mesh.indices.size() * 4;
    const size_t posBytes = mesh.positions.size() * 12;
    const size_t nrmBytes = mesh.hasNormals ? mesh.normals.size() * 12 : 0;
    const size_t uvBytes = mesh.hasUVs ? mesh.uvs.size() * 8 : 0;
    bin.reserve(idxBytes + posBytes + nrmBytes + uvBytes);
    appendPadded(bin, mesh.indices.data(), idxBytes);
    appendPadded(bin, mesh.positions.data(), posBytes);
    if (mesh.hasNormals) appendPadded(bin, mesh.normals.data(), nrmBytes);
    if (mesh.hasUVs) appendPadded(bin, mesh.uvs.data(), uvBytes);

    // Views and accessors: 0 indices, 1 positions, 2 normals (opt), 3 uvs (opt).
    std::ostringstream json;
    json.precision(9); // POSITION min/max must match the stored floats
    json << "{\"asset\":{\"version\":\"2.0\",\"generator\":\"PrismView\"},"
         << "\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],"
         << "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":1";
    size_t accessor = 2;
    if (mesh.hasNormals) json << ",\"NORMAL\":" << accessor++;
    if (mesh.hasUVs) json << ",\"TEXCOORD_0\":" << accessor++;
    json << "},\"indices\":0,\"mode\":4}]}],";
    json << "\"buffers\":[{\"byteLength\":" << bin.size() << "}],\"bufferViews\":[";
    json << "{\"buffer\":0,\"byteOffset\":0,\"byteLength\":" << idxBytes << ",\"target\":34963},";
    json << "{\"buffer\":0,\"byteOffset\":" << idxBytes << ",\"byteLength\":" << posBytes << ",\"target\":34962}";
    size_t offset = idxBytes + posBytes;
    if (mesh.hasNormals) {
        json << ",{\"buffer\":0,\"byteOffset\":" << offset << ",\"byteLength\":" << nrmBytes << ",\"target\":34962}";
        offset += nrmBytes;
    }
    if (mesh.hasUVs) {
        json << ",{\"buffer\":0,\"byteOffset\":" << offset << ",\"byteLength\":" << uvBytes << ",\"target\":34962}";
    }
    json << "],\"accessors\":[";
    json << "{\"bufferView\":0,\"byteOffset\":0,\"componentType\":5125,\"count\":" << mesh.indices.size()
         << ",\"type\":\"SCALAR\"},";
    json << "{\"bufferView\":1,\"byteOffset\":0,\"componentType\":5126,\"count\":" << mesh.positions.size()
         << ",\"type\":\"VEC3\",\"min\":[" << mn.x << ',' << mn.y << ',' << mn.z << "],\"max\":[" << mx.x << ','
         << mx.y << ',' << mx.z << "]}";
    size_t view = 2;
    if (mesh.hasNormals) {
        json << ",{\"bufferView\":" << view++ << ",\"byteOffset\":0,\"componentType\":5126,\"count\":"
             << mesh.normals.size() << ",\"type\":\"VEC3\"}";
    }
    if (mesh.hasUVs) {
        json << ",{\"bufferView\":" << view << ",\"byteOffset\":0,\"componentType\":5126,\"count\":"
             << mesh.uvs.size() << ",\"type\":\"VEC2\"}";
    }
    json << "]}";

    // JSON chunk is padded with spaces, BIN chunk with zeros, both to 4 bytes.
    std::string jsonStr = json.str();
    while (jsonStr.size() % 4 != 0) jsonStr.push_back(' ');
    while (bin.size() % 4 != 0) bin.push_back('\0');

    const uint32_t jsonLen = static_cast<uint32_t>(jsonStr.size());
    const uint32_t binLen = static_cast<uint32_t>(bin.size());
    const uint32_t total = 12 + 8 + jsonLen + 8 + binLen;

    std::ofstream f(fs::u8path(path), std::ios::binary | std::ios::trunc);
    if (!f) {
        err = "Cannot write " + path;
        return false;
    }
    auto w32 = [&f](uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
    w32(0x46546C67u); // "glTF"
    w32(2u);
    w32(total);
    w32(jsonLen);
    w32(0x4E4F534Au); // "JSON"
    f.write(jsonStr.data(), static_cast<std::streamsize>(jsonStr.size()));
    w32(binLen);
    w32(0x004E4942u); // "BIN\0"
    f.write(bin.data(), static_cast<std::streamsize>(bin.size()));
    f.flush();
    if (!f) {
        err = "Failed writing " + path;
        return false;
    }
    return true;
}

} // namespace pv::convert_detail
