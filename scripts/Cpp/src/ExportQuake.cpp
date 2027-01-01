#include "ExportBytes.h"

#include <assimp/types.h>

#include "assimp/code/AssetLib/MD2/MD2NormalTable.h"

namespace pv::convert_detail {
namespace {

unsigned nearestMd2Normal(const ExportVec& n) {
    unsigned best = 0;
    float bestDot = -2.0f;
    const unsigned count = sizeof(g_avNormals) / sizeof(g_avNormals[0]);
    for (unsigned i = 0; i < count; ++i) {
        const float dot = n.x * g_avNormals[i][0] + n.y * g_avNormals[i][1] + n.z * g_avNormals[i][2];
        if (dot > bestDot) {
            bestDot = dot;
            best = i;
        }
    }
    return best;
}

bool md2(const std::filesystem::path& file, const ExportModel& model, std::string& err) {
    const ExportPart p = mergeParts(model);
    const size_t vertices = p.positions.size(), faces = p.indices.size() / 3;
    if (!fitsLimit(vertices, 65535, "vertices", err) || !fitsLimit(faces, 65535, "triangles", err)) return false;

    // Positions are stored in one byte per axis, inside the model's bounding box.
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    for (const ExportVec& source : p.positions) {
        const ExportVec v = toZUp(source);
        const float c[3] = {v.x, v.y, v.z};
        for (int a = 0; a < 3; ++a) {
            lo[a] = std::min(lo[a], c[a]);
            hi[a] = std::max(hi[a], c[a]);
        }
    }
    float scale[3];
    for (int a = 0; a < 3; ++a) scale[a] = hi[a] > lo[a] ? (hi[a] - lo[a]) / 255.0f : 1.0f;

    constexpr size_t kHeader = 68, kSkin = 64, kSize = 4096;
    const size_t frameSize = 40 + 4 * vertices;
    const size_t offSkins = kHeader, offUv = offSkins + kSkin, offTris = offUv + 4 * vertices;
    const size_t offFrames = offTris + 12 * faces, offGl = offFrames + frameSize, end = offGl + 4;

    Bytes out;
    out.data = "IDP2";
    for (const size_t v : {size_t(8), kSize, kSize, frameSize, size_t(1), vertices, vertices, faces, size_t(1),
                           size_t(1), offSkins, offUv, offTris, offFrames, offGl, end}) {
        out.u32(v);
    }
    out.name(p.texture.empty() ? "skin" : p.texture, kSkin);
    const auto texel = [](float v) { return static_cast<size_t>(std::fmin(std::fmax(v, 0.0f), 1.0f) * 4096.0f + 0.5f); };
    for (const ExportVec& t : p.uvs) {
        out.u16(texel(t.x));
        out.u16(texel(1.0f - t.y));
    }
    for (size_t f = 0; f < faces; ++f) {
        for (int twice = 0; twice < 2; ++twice) {
            for (const size_t k : {2, 1, 0}) out.u16(p.indices[3 * f + k]);
        }
    }
    for (const float s : scale) out.f32(s);
    for (const float l : lo) out.f32(l);
    out.name("frame0", 16);
    for (size_t i = 0; i < vertices; ++i) {
        const ExportVec v = toZUp(p.positions[i]);
        const float c[3] = {v.x, v.y, v.z};
        for (int a = 0; a < 3; ++a) out.u8(static_cast<unsigned>((c[a] - lo[a]) / scale[a] + 0.5f));
        out.u8(nearestMd2Normal(toZUp(p.normals[i])));
    }
    out.u32(0);
    return saveBytes(file, out.data, err);
}

bool ms3d(const std::filesystem::path& file, const ExportModel& model, std::string& err) {
    size_t vertices = 0, faces = 0;
    for (const ExportPart& p : model.parts) {
        vertices += p.positions.size();
        faces += p.indices.size() / 3;
    }
    if (!fitsLimit(vertices, 65535, "vertices", err) || !fitsLimit(faces, 65535, "triangles", err) ||
        !fitsLimit(model.parts.size(), 127, "materials", err)) {
        return false;
    }
    Bytes out;
    out.data = "MS3D000000";
    out.u32(4);
    out.u16(vertices);
    for (const ExportPart& p : model.parts) {
        for (const ExportVec& v : p.positions) {
            out.u8(0);
            out.vec(v);
            out.u8(255); // no bone
            out.u8(0);
        }
    }
    out.u16(faces);
    size_t base = 0;
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            const uint32_t c[3] = {p.indices[i], p.indices[i + 1], p.indices[i + 2]};
            out.u16(0);
            for (const uint32_t k : c) out.u16(base + k);
            for (const uint32_t k : c) out.vec(p.normals[k]);
            for (const uint32_t k : c) out.f32(p.uvs[k].x);
            for (const uint32_t k : c) out.f32(1.0f - p.uvs[k].y);
            out.u8(1);
            out.u8(m);
        }
        base += p.positions.size();
    }
    out.u16(model.parts.size());
    size_t face = 0;
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const size_t count = model.parts[m].indices.size() / 3;
        out.u8(0);
        out.name("part" + std::to_string(m), 32);
        out.u16(count);
        for (size_t i = 0; i < count; ++i) out.u16(face++);
        out.u8(m);
    }
    out.u16(model.parts.size());
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        out.name("mat" + std::to_string(m), 32);
        for (const float v : {0.2f, 0.2f, 0.2f, 1.0f, p.r, p.g, p.b, 1.0f, 0.2f, 0.2f, 0.2f, 1.0f, 0.0f, 0.0f, 0.0f,
                              1.0f, 10.0f, 1.0f}) {
            out.f32(v);
        }
        out.u8(0);
        out.name(p.texture, 128);
        out.name("", 128);
    }
    out.f32(24.0f);
    out.f32(0.0f);
    out.u32(1);
    out.u16(0); // joints
    return saveBytes(file, out.data, err);
}

// Quake 1 model: one mesh, one 8-bit skin, byte positions.
bool mdl(const std::filesystem::path& file, const ExportModel& model, std::string& err) {
    const ExportPart p = mergeParts(model);
    const size_t vertices = p.positions.size(), faces = p.indices.size() / 3;
    if (!fitsLimit(vertices, 65535, "vertices", err) || !fitsLimit(faces, 65535, "triangles", err)) return false;
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    for (const ExportVec& source : p.positions) {
        const ExportVec v = toZUp(source);
        const float c[3] = {v.x, v.y, v.z};
        for (int a = 0; a < 3; ++a) {
            lo[a] = std::min(lo[a], c[a]);
            hi[a] = std::max(hi[a], c[a]);
        }
    }
    float scale[3];
    for (int a = 0; a < 3; ++a) scale[a] = hi[a] > lo[a] ? (hi[a] - lo[a]) / 255.0f : 1.0f;

    constexpr int kSkin = 256;
    Bytes out;
    out.data = "IDPO";
    out.u32(6);
    for (const float v : scale) out.f32(v);
    for (const float v : lo) out.f32(v);
    for (int i = 0; i < 4; ++i) out.f32(0.0f); // bounding radius, eye position
    for (const size_t v : {size_t(1), size_t(kSkin), size_t(kSkin), vertices, faces, size_t(1), size_t(0), size_t(0)}) {
        out.u32(v);
    }
    out.f32(1.0f);
    out.u32(0); // single skin
    out.data.append(kSkin * kSkin, '\x0f');
    const auto texel = [](float v) {
        return static_cast<uint32_t>(std::fmin(std::fmax(v * kSkin - 0.5f, 0.0f), kSkin - 1.0f) + 0.5f);
    };
    for (const ExportVec& t : p.uvs) {
        out.u32(0);
        out.u32(texel(t.x));
        out.u32(texel(1.0f - t.y));
    }
    for (size_t f = 0; f < faces; ++f) {
        out.u32(1);
        for (const size_t k : {2, 1, 0}) out.u32(p.indices[3 * f + k]);
    }
    out.u32(0); // one single frame
    out.u32(0); // bounding box minimum and maximum
    out.u32(0xFFFFFFFFu);
    out.name("frame0", 16);
    for (size_t i = 0; i < vertices; ++i) {
        const ExportVec v = toZUp(p.positions[i]);
        const float c[3] = {v.x, v.y, v.z};
        for (int a = 0; a < 3; ++a) out.u8(static_cast<unsigned>((c[a] - lo[a]) / scale[a] + 0.5f));
        out.u8(nearestMd2Normal(toZUp(p.normals[i])));
    }
    return saveBytes(file, out.data, err);
}

// MD3 and MDC store positions as 16-bit steps of 1/64 unit.
bool fitsFixedPoint(const ExportModel& model, std::string& err) {
    for (const ExportPart& p : model.parts) {
        for (const ExportVec& v : p.positions) {
            if (std::fabs(v.x) > 511.0f || std::fabs(v.y) > 511.0f || std::fabs(v.z) > 511.0f) {
                err = "The model reaches more than 511 units from the origin; this format cannot hold it.";
                return false;
            }
        }
    }
    return true;
}

uint16_t latLng(const ExportVec& n) {
    constexpr float kSteps = 128.0f / 3.14159265f;
    const int lat = static_cast<int>(std::lround(std::atan2(n.y, n.x) * kSteps)) & 0xff;
    const int lng = static_cast<int>(std::lround(std::acos(std::fmin(std::fmax(n.z, -1.0f), 1.0f)) * kSteps)) & 0xff;
    return static_cast<uint16_t>((lat << 8) | lng);
}

void fixedVertex(Bytes& out, const ExportVec& position, const ExportVec& normal) {
    const ExportVec v = toZUp(position);
    for (const float c : {v.x, v.y, v.z}) out.put(static_cast<int16_t>(std::lround(c * 64.0f)));
    out.u16(latLng(toZUp(normal)));
}

void frameBox(Bytes& out) {
    for (int i = 0; i < 10; ++i) out.f32(0.0f); // bounds, origin, radius
    out.name("frame0", 16);
}

bool md3(const std::filesystem::path& file, const ExportModel& model, std::string& err) {
    if (!fitsFixedPoint(model, err) || !fitsLimit(model.parts.size(), 32, "materials", err)) return false;
    Bytes out;
    out.data = "IDP3";
    out.u32(15);
    out.name("model", 64);
    const size_t offFrames = 108, offSurfaces = offFrames + 56;
    for (const size_t v : {size_t(0), size_t(1), size_t(0), model.parts.size(), size_t(0), offFrames, offSurfaces,
                           offSurfaces, size_t(0)}) {
        out.u32(v);
    }
    frameBox(out);
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        const size_t vertices = p.positions.size(), faces = p.indices.size() / 3;
        if (!fitsLimit(vertices, 4096, "vertices in one part", err) ||
            !fitsLimit(faces, 8192, "triangles in one part", err)) {
            return false;
        }
        const size_t offTris = 108, offShaders = offTris + 12 * faces, offSt = offShaders + 68;
        const size_t offXyz = offSt + 8 * vertices, end = offXyz + 8 * vertices;
        out.data += "IDP3";
        out.name("part" + std::to_string(m), 64);
        for (const size_t v : {size_t(0), size_t(1), size_t(1), vertices, faces, offTris, offShaders, offSt, offXyz, end}) {
            out.u32(v);
        }
        for (size_t f = 0; f < faces; ++f) {
            for (const size_t k : {0, 2, 1}) out.u32(p.indices[3 * f + k]);
        }
        out.name(p.texture.empty() ? "mat" + std::to_string(m) : p.texture, 64);
        out.u32(0);
        for (const ExportVec& t : p.uvs) {
            out.f32(t.x);
            out.f32(1.0f - t.y);
        }
        for (size_t i = 0; i < vertices; ++i) fixedVertex(out, p.positions[i], p.normals[i]);
    }
    out.patch(104, static_cast<uint32_t>(out.data.size()));
    return saveBytes(file, out.data, err);
}

bool mdc(const std::filesystem::path& file, const ExportModel& model, std::string& err) {
    if (!fitsFixedPoint(model, err) || !fitsLimit(model.parts.size(), 32, "materials", err)) return false;
    Bytes out;
    out.data = "IDPC";
    out.u32(2);
    out.name("model", 64);
    const size_t offFrames = 112, offSurfaces = offFrames + 56;
    for (const size_t v : {size_t(0), size_t(1), size_t(0), model.parts.size(), size_t(0), offFrames, offSurfaces,
                           offSurfaces, offSurfaces, size_t(0)}) {
        out.u32(v);
    }
    frameBox(out);
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        const size_t vertices = p.positions.size(), faces = p.indices.size() / 3;
        if (!fitsLimit(vertices, 4096, "vertices in one part", err) ||
            !fitsLimit(faces, 8192, "triangles in one part", err)) {
            return false;
        }
        const size_t offTris = 124, offShaders = offTris + 12 * faces, offSt = offShaders + 68;
        const size_t offXyz = offSt + 8 * vertices, offBaseFrames = offXyz + 8 * vertices;
        const size_t offCompFrames = offBaseFrames + 2, end = offCompFrames + 2;
        out.data += "IDPC";
        out.name("part" + std::to_string(m), 64);
        for (const size_t v : {size_t(0), size_t(0), size_t(1), size_t(1), vertices, faces, offTris, offShaders, offSt,
                               offXyz, end, offBaseFrames, offCompFrames, end}) {
            out.u32(v);
        }
        for (size_t f = 0; f < faces; ++f) {
            for (const size_t k : {2, 1, 0}) out.u32(p.indices[3 * f + k]);
        }
        out.name(p.texture.empty() ? "mat" + std::to_string(m) : p.texture, 64);
        out.u32(0);
        for (const ExportVec& t : p.uvs) {
            out.f32(t.x);
            out.f32(1.0f - t.y);
        }
        for (size_t i = 0; i < vertices; ++i) fixedVertex(out, p.positions[i], p.normals[i]);
        out.u16(0);
        out.u16(0xFFFF);
    }
    out.patch(108, static_cast<uint32_t>(out.data.size()));
    return saveBytes(file, out.data, err);
}

} // namespace

bool writeBinaryExtra(const std::string& ext, const std::filesystem::path& file, const ExportModel& model,
                      std::string& err) {
    if (ext == ".md2") return md2(file, model, err);
    if (ext == ".md3") return md3(file, model, err);
    if (ext == ".mdc") return mdc(file, model, err);
    if (ext == ".mdl") return mdl(file, model, err);
    if (ext == ".ms3d") return ms3d(file, model, err);
    err = "Unsupported output format: " + ext;
    return false;
}

} // namespace pv::convert_detail
