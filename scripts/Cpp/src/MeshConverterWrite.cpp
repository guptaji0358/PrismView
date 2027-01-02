#include "MeshConverterInternal.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace fs = std::filesystem;

namespace pv::convert_detail {

namespace {

bool openOut(const std::string& path, std::ofstream& f, std::string& err) {
    f.open(fs::u8path(path), std::ios::binary | std::ios::trunc);
    if (!f) {
        err = "Cannot write " + path;
        return false;
    }
    return true;
}

// Binary output is built in memory and written once: many small stream writes are slow.
void putLe32(std::string& o, uint32_t v) {
    o.append(reinterpret_cast<const char*>(&v), 4);
}

void putLeFloat(std::string& o, float v) {
    o.append(reinterpret_cast<const char*>(&v), 4);
}

Vec3 faceNormal(const Vec3& a, const Vec3& b, const Vec3& c) {
    const Vec3 e1{b.x - a.x, b.y - a.y, b.z - a.z};
    const Vec3 e2{c.x - a.x, c.y - a.y, c.z - a.z};
    Vec3 n{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
    const float len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    if (len > 1e-20f) {
        n.x /= len;
        n.y /= len;
        n.z /= len;
    }
    return n;
}

} // namespace

bool writeObj(const std::string& path, const FlatMesh& mesh, std::string& err) {
    std::ofstream f;
    if (!openOut(path, f, err)) return false;
    f << std::setprecision(9);
    f << "# Written by PrismView\n";
    for (const Vec3& p : mesh.positions) f << "v " << p.x << ' ' << p.y << ' ' << p.z << '\n';
    if (mesh.hasUVs) {
        for (const Vec2& t : mesh.uvs) f << "vt " << t.x << ' ' << 1.0f - t.y << '\n';
    }
    if (mesh.hasNormals) {
        for (const Vec3& n : mesh.normals) f << "vn " << n.x << ' ' << n.y << ' ' << n.z << '\n';
    }
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        f << 'f';
        for (size_t k = 0; k < 3; ++k) {
            const size_t id = static_cast<size_t>(mesh.indices[i + k]) + 1;
            f << ' ' << id;
            if (mesh.hasUVs || mesh.hasNormals) f << '/';
            if (mesh.hasUVs) f << id;
            if (mesh.hasNormals) f << '/' << id;
        }
        f << '\n';
    }
    f.flush();
    if (!f) {
        err = "Failed writing " + path;
        return false;
    }
    return true;
}

bool writeStl(const std::string& path, const FlatMesh& mesh, std::string& err) {
    std::ofstream f;
    if (!openOut(path, f, err)) return false;
    char header[80] = {};
    std::strncpy(header, "Written by PrismView (binary STL)", sizeof(header) - 1);
    const size_t triCount = mesh.indices.size() / 3;
    std::string out(header, 80);
    out.reserve(84 + 50 * triCount);
    putLe32(out, static_cast<uint32_t>(triCount));
    for (size_t t = 0; t < triCount; ++t) {
        const Vec3& a = mesh.positions[mesh.indices[3 * t]];
        const Vec3& b = mesh.positions[mesh.indices[3 * t + 1]];
        const Vec3& c = mesh.positions[mesh.indices[3 * t + 2]];
        const Vec3 n = faceNormal(a, b, c);
        putLeFloat(out, n.x);
        putLeFloat(out, n.y);
        putLeFloat(out, n.z);
        for (const Vec3* p : {&a, &b, &c}) {
            putLeFloat(out, p->x);
            putLeFloat(out, p->y);
            putLeFloat(out, p->z);
        }
        out.append(2, '\0'); // attribute byte count
    }
    f.write(out.data(), static_cast<std::streamsize>(out.size()));
    f.flush();
    if (!f) {
        err = "Failed writing " + path;
        return false;
    }
    return true;
}

bool writePly(const std::string& path, const FlatMesh& mesh, std::string& err) {
    std::ofstream f;
    if (!openOut(path, f, err)) return false;
    f << "ply\nformat binary_little_endian 1.0\n"
      << "comment Written by PrismView\n"
      << "element vertex " << mesh.positions.size() << "\n"
      << "property float x\nproperty float y\nproperty float z\n";
    if (mesh.hasNormals) f << "property float nx\nproperty float ny\nproperty float nz\n";
    if (mesh.hasUVs) f << "property float s\nproperty float t\n";
    f << "element face " << mesh.indices.size() / 3 << "\n"
      << "property list uchar uint vertex_indices\n"
      << "end_header\n";

    std::string out;
    out.reserve(mesh.positions.size() * 32 + mesh.indices.size() / 3 * 13);
    for (size_t i = 0; i < mesh.positions.size(); ++i) {
        const Vec3& p = mesh.positions[i];
        putLeFloat(out, p.x);
        putLeFloat(out, p.y);
        putLeFloat(out, p.z);
        if (mesh.hasNormals) {
            putLeFloat(out, mesh.normals[i].x);
            putLeFloat(out, mesh.normals[i].y);
            putLeFloat(out, mesh.normals[i].z);
        }
        if (mesh.hasUVs) {
            putLeFloat(out, mesh.uvs[i].x);
            putLeFloat(out, 1.0f - mesh.uvs[i].y);
        }
    }
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        out.push_back(3);
        putLe32(out, mesh.indices[i]);
        putLe32(out, mesh.indices[i + 1]);
        putLe32(out, mesh.indices[i + 2]);
    }
    f.write(out.data(), static_cast<std::streamsize>(out.size()));
    f.flush();
    if (!f) {
        err = "Failed writing " + path;
        return false;
    }
    return true;
}

} // namespace pv::convert_detail
