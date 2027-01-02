// OBJ, STL and PLY reading. The parsing is in the Rust core (scripts/Rust/src/mesh).
#include "MeshConverterInternal.h"

#include "pv_core.h"

#include <cstring>

namespace pv::convert_detail {

static_assert(sizeof(Vec3) == 3 * sizeof(float), "Vec3 must be three packed floats");
static_assert(sizeof(Vec2) == 2 * sizeof(float), "Vec2 must be two packed floats");

namespace {

bool readMesh(const std::string& path, PvMeshFormat format, FlatMesh& out, std::string& err) {
    // The guard frees the Rust memory even if a copy below throws.
    struct Guard {
        PvMesh mesh;
        ~Guard() { pv_mesh_free(&mesh); }
    } guard{pv_mesh_read(path.c_str(), format)};
    const PvMesh& mesh = guard.mesh;
    if (mesh.error) {
        err = mesh.error;
        return false;
    }
    const Vec3* positions = reinterpret_cast<const Vec3*>(mesh.positions);
    const Vec3* normals = reinterpret_cast<const Vec3*>(mesh.normals);
    const Vec2* uvs = reinterpret_cast<const Vec2*>(mesh.uvs);
    out.positions.assign(positions, positions + mesh.vertex_count);
    out.normals.assign(normals, normals + mesh.vertex_count);
    out.uvs.assign(uvs, uvs + mesh.vertex_count);
    out.indices.assign(mesh.indices, mesh.indices + mesh.index_count);
    out.hasNormals = mesh.has_normals != 0;
    out.hasUVs = mesh.has_uvs != 0;
    return true;
}

} // namespace

bool readObj(const std::string& path, FlatMesh& out, std::string& err) {
    return readMesh(path, PV_MESH_OBJ, out, err);
}

bool readStl(const std::string& path, FlatMesh& out, std::string& err) {
    return readMesh(path, PV_MESH_STL, out, err);
}

bool readPly(const std::string& path, FlatMesh& out, std::string& err) {
    return readMesh(path, PV_MESH_PLY, out, err);
}

} // namespace pv::convert_detail
