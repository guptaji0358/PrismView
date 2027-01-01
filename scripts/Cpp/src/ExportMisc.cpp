#include "ExportBytes.h"

#include <array>
#include <map>

namespace pv::convert_detail {
namespace {

// MikuMikuDance: one bone that holds every vertex; left-handed, v = 0 at the top.
bool pmx(const std::filesystem::path& file, const ExportModel& model, std::string& err) {
    Bytes out;
    const auto text = [&out](const std::string& s) {
        out.u32(s.size());
        out.data += s;
    };
    size_t vertices = 0, indices = 0;
    std::vector<std::string> textures;
    for (const ExportPart& p : model.parts) {
        vertices += p.positions.size();
        indices += p.indices.size();
        if (!p.texture.empty()) textures.push_back(p.texture);
    }
    out.data = "PMX ";
    out.f32(2.0f);
    for (const unsigned v : {8u, 1u /* UTF-8 */, 0u, 4u, 4u, 4u, 4u, 4u, 4u}) out.u8(v);
    text("model");
    text("model");
    text("");
    text("");
    out.u32(vertices);
    for (const ExportPart& p : model.parts) {
        for (size_t i = 0; i < p.positions.size(); ++i) {
            out.vec(mirrorZ(p.positions[i]));
            out.vec(mirrorZ(p.normals[i]));
            out.f32(p.uvs[i].x);
            out.f32(1.0f - p.uvs[i].y);
            out.u8(0); // BDEF1
            out.u32(0);
            out.f32(1.0f);
        }
    }
    out.u32(indices);
    size_t base = 0;
    for (const ExportPart& p : model.parts) {
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            for (const size_t k : {0, 2, 1}) out.u32(base + p.indices[i + k]);
        }
        base += p.positions.size();
    }
    out.u32(textures.size());
    for (const std::string& t : textures) text(t);
    out.u32(model.parts.size());
    int texture = 0;
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        text("mat" + std::to_string(m));
        text("mat" + std::to_string(m));
        for (const float v : {p.r, p.g, p.b, 1.0f, 0.2f, 0.2f, 0.2f, 10.0f, 0.2f, 0.2f, 0.2f}) out.f32(v);
        out.u8(0);
        for (int i = 0; i < 5; ++i) out.f32(0.0f); // edge colour and size
        out.put(static_cast<int32_t>(p.texture.empty() ? -1 : texture++));
        out.put(static_cast<int32_t>(-1));
        out.u8(0);
        out.u8(1); // shared toon
        out.u8(0);
        text("");
        out.u32(p.indices.size());
    }
    out.u32(1); // bones
    text("root");
    text("root");
    for (int i = 0; i < 3; ++i) out.f32(0.0f);
    out.put(static_cast<int32_t>(-1));
    out.u32(0);
    out.u16(0);
    for (int i = 0; i < 3; ++i) out.f32(0.0f);
    for (int i = 0; i < 4; ++i) out.u32(0); // morphs, frames, rigid bodies, joints
    return saveBytes(file, out.data, err);
}

// Nendo: big-endian winged-edge objects. Corners at the same place share a vertex, so a closed
// mesh keeps its edges; an edge without a partner face is stored with that one face.
struct BigEndian {
    std::string data;
    void u8(unsigned v) { data += static_cast<char>(v); }
    void u32(size_t v) {
        for (int shift = 24; shift >= 0; shift -= 8) u8((v >> shift) & 0xff);
    }
    void f32(float v) {
        uint32_t bits;
        std::memcpy(&bits, &v, 4);
        u32(bits);
    }
};

struct NdoEdge {
    uint32_t e[8] = {};
    bool paired = false;
};

bool ndo(const std::filesystem::path& file, const ExportModel& model, std::string& err) {
    if (!fitsLimit(model.parts.size(), 255, "materials", err)) return false;
    BigEndian out;
    out.data = "nendo 1.2";
    for (int i = 0; i < 4; ++i) out.u8(0);
    out.u8(static_cast<unsigned>(model.parts.size()));
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        std::map<std::array<float, 3>, uint32_t> known;
        std::vector<ExportVec> points;
        std::vector<uint32_t> remap;
        for (const ExportVec& v : p.positions) {
            const auto found = known.emplace(std::array<float, 3>{v.x, v.y, v.z}, static_cast<uint32_t>(points.size()));
            if (found.second) points.push_back(v);
            remap.push_back(found.first->second);
        }
        std::vector<NdoEdge> edges;
        std::map<std::pair<uint32_t, uint32_t>, size_t> open; // directed edge still waiting for its other face
        const size_t faces = p.indices.size() / 3;
        for (size_t f = 0; f < faces; ++f) {
            uint32_t corner[3], index[3];
            bool second[3];
            for (int k = 0; k < 3; ++k) corner[k] = remap[p.indices[3 * f + k]];
            for (int k = 0; k < 3; ++k) {
                const uint32_t a = corner[k], b = corner[(k + 1) % 3];
                const auto partner = open.find({b, a});
                second[k] = partner != open.end();
                if (second[k]) {
                    index[k] = static_cast<uint32_t>(partner->second);
                    edges[index[k]].paired = true;
                    edges[index[k]].e[3] = static_cast<uint32_t>(f);
                    open.erase(partner);
                } else {
                    index[k] = static_cast<uint32_t>(edges.size());
                    NdoEdge edge;
                    edge.e[0] = a;
                    edge.e[1] = b;
                    edge.e[2] = edge.e[3] = static_cast<uint32_t>(f);
                    edges.push_back(edge);
                    open.emplace(std::make_pair(a, b), index[k]);
                }
            }
            for (int k = 0; k < 3; ++k) {
                NdoEdge& edge = edges[index[k]];
                const int side = second[k] ? 1 : 0;
                edge.e[4 + side] = index[(k + 1) % 3];
                edge.e[6 + side] = index[(k + 2) % 3];
            }
        }
        // An edge with one face names it twice; the reader then takes the second side.
        for (NdoEdge& edge : edges) {
            if (edge.paired) continue;
            edge.e[1] = edge.e[0];
            edge.e[5] = edge.e[4];
            edge.e[7] = edge.e[6];
        }
        const std::string name = "part" + std::to_string(m);
        out.u8(1);
        out.u32(name.size());
        out.data += name;
        out.data.append(76, '\0');
        out.u32(edges.size());
        for (const NdoEdge& edge : edges) {
            for (const uint32_t v : edge.e) out.u32(v);
            out.u8(0);
            for (int i = 0; i < 8; ++i) out.u8(200);
        }
        std::vector<size_t> faceEdge(faces, 0), vertexEdge(points.size(), 0);
        for (size_t i = 0; i < edges.size(); ++i) {
            faceEdge[edges[i].e[2]] = i;
            faceEdge[edges[i].e[3]] = i;
            vertexEdge[edges[i].e[0]] = i;
            vertexEdge[edges[i].e[1]] = i;
        }
        out.u32(faces);
        for (const size_t e : faceEdge) out.u32(e);
        out.u32(points.size());
        for (size_t i = 0; i < points.size(); ++i) {
            out.u32(vertexEdge[i]);
            out.f32(points[i].x);
            out.f32(points[i].y);
            out.f32(points[i].z);
        }
        out.u32(0);
        out.u32(0);
        out.u8(0); // no painted texture
    }
    return saveBytes(file, out.data, err);
}

} // namespace

bool writeMiscExtra(const std::string& ext, const std::filesystem::path& file, const ExportModel& model,
                    std::string& err) {
    if (ext == ".pmx") return pmx(file, model, err);
    if (ext == ".ndo") return ndo(file, model, err);
    err = "Unsupported output format: " + ext;
    return false;
}

} // namespace pv::convert_detail
