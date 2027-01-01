#include "ExportBytes.h"

namespace pv::convert_detail {
namespace {

bool iqm(const std::filesystem::path& file, const ExportModel& model, std::string& err) {
    size_t vertices = 0, faces = 0;
    std::string text(1, '\0');
    std::vector<size_t> names;
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        vertices += p.positions.size();
        faces += p.indices.size() / 3;
        names.push_back(text.size());
        text += p.texture.empty() ? "mat" + std::to_string(m) : p.texture;
        text += '\0';
    }
    while (text.size() % 4 != 0) text += '\0';

    const size_t offText = 124, offMeshes = offText + text.size(), offArrays = offMeshes + 24 * model.parts.size();
    const size_t offPositions = offArrays + 3 * 20, offUvs = offPositions + 12 * vertices;
    const size_t offNormals = offUvs + 8 * vertices, offTris = offNormals + 12 * vertices;
    const size_t end = offTris + 12 * faces;

    Bytes out;
    out.data.assign("INTERQUAKEMODEL\0", 16);
    for (const size_t v : {size_t(2), end, size_t(0), text.size(), offText, model.parts.size(), offMeshes, size_t(3),
                           vertices, offArrays, faces, offTris}) {
        out.u32(v);
    }
    out.data.resize(offText, '\0'); // no adjacency, joints, animation, comment or extensions
    out.data += text;
    size_t firstVertex = 0, firstFace = 0;
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        for (const size_t v : {names[m], names[m], firstVertex, p.positions.size(), firstFace, p.indices.size() / 3}) {
            out.u32(v);
        }
        firstVertex += p.positions.size();
        firstFace += p.indices.size() / 3;
    }
    const size_t arrays[3][3] = {{0, 3, offPositions}, {1, 2, offUvs}, {2, 3, offNormals}};
    for (const auto& a : arrays) {
        for (const size_t v : {a[0], size_t(0), size_t(7), a[1], a[2]}) out.u32(v); // 7 = float
    }
    for (const ExportPart& p : model.parts) {
        for (const ExportVec& v : p.positions) out.vec(toZUp(v));
    }
    for (const ExportPart& p : model.parts) {
        for (const ExportVec& t : p.uvs) {
            out.f32(t.x);
            out.f32(1.0f - t.y);
        }
    }
    for (const ExportPart& p : model.parts) {
        for (const ExportVec& n : p.normals) out.vec(toZUp(n));
    }
    size_t base = 0;
    for (const ExportPart& p : model.parts) {
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            for (const size_t k : {0, 2, 1}) out.u32(base + p.indices[i + k]);
        }
        base += p.positions.size();
    }
    return saveBytes(file, out.data, err);
}

// Blitz3D: nested chunks, each a four-letter tag and a length.
size_t openChunk(Bytes& out, const char* tag) {
    out.data += tag;
    out.u32(0);
    return out.data.size() - 4;
}
void closeChunk(Bytes& out, size_t at) { out.patch(at, static_cast<uint32_t>(out.data.size() - at - 4)); }

bool b3d(const std::filesystem::path& file, const ExportModel& model, std::string& err) {
    Bytes out;
    const auto cstr = [&out](const std::string& s) { out.data.append(s.c_str(), s.size() + 1); };
    const size_t root = openChunk(out, "BB3D");
    out.u32(1);
    size_t chunk = openChunk(out, "TEXS");
    for (const ExportPart& p : model.parts) {
        if (p.texture.empty()) continue;
        cstr(p.texture);
        out.u32(1);
        out.u32(2);
        for (const float v : {0.0f, 0.0f, 1.0f, 1.0f, 0.0f}) out.f32(v);
    }
    closeChunk(out, chunk);
    chunk = openChunk(out, "BRUS");
    out.u32(1);
    int texture = 0;
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        cstr("mat" + std::to_string(m));
        for (const float v : {p.r, p.g, p.b, 1.0f, 0.0f}) out.f32(v);
        out.u32(1);
        out.u32(0);
        out.put(static_cast<int32_t>(p.texture.empty() ? -1 : texture++));
    }
    closeChunk(out, chunk);
    const size_t node = openChunk(out, "NODE");
    cstr("model");
    for (const float v : {0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f}) out.f32(v);
    const size_t mesh = openChunk(out, "MESH");
    out.put(static_cast<int32_t>(-1));
    chunk = openChunk(out, "VRTS");
    out.u32(1); // with normals
    out.u32(1);
    out.u32(2);
    for (const ExportPart& p : model.parts) {
        for (size_t i = 0; i < p.positions.size(); ++i) {
            out.vec(mirrorZ(p.positions[i])); // left-handed
            out.vec(mirrorZ(p.normals[i]));
            out.f32(p.uvs[i].x);
            out.f32(1.0f - p.uvs[i].y);
        }
    }
    closeChunk(out, chunk);
    size_t base = 0;
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        chunk = openChunk(out, "TRIS");
        out.u32(m);
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            for (const size_t k : {0, 2, 1}) out.u32(base + p.indices[i + k]);
        }
        closeChunk(out, chunk);
        base += p.positions.size();
    }
    closeChunk(out, mesh);
    closeChunk(out, node);
    closeChunk(out, root);
    return saveBytes(file, out.data, err);
}

// LightWave object (IFF, big-endian).
struct Iff {
    std::string data;
    void u8(unsigned v) { data += static_cast<char>(v); }
    void u16(size_t v) { u8((v >> 8) & 0xff); u8(v & 0xff); }
    void u32(size_t v) { u16((v >> 16) & 0xffff); u16(v & 0xffff); }
    void f32(float v) {
        uint32_t bits;
        std::memcpy(&bits, &v, 4);
        u32(bits);
    }
    void index(size_t v) { // "VX": two bytes, or four for large values
        if (v < 0xFF00) u16(v);
        else u32(v | 0xFF000000u);
    }
    void name(const std::string& s) { // zero-terminated, padded to even length
        data.append(s.c_str(), s.size() + 1);
        if (data.size() % 2 != 0) data += '\0';
    }
    void chunk(const char* tag, const Iff& body) {
        data += tag;
        u32(body.data.size());
        data += body.data;
        if (body.data.size() % 2 != 0) data += '\0';
    }
    void sub(const char* tag, const Iff& body) {
        data += tag;
        u16(body.data.size());
        data += body.data;
        if (body.data.size() % 2 != 0) data += '\0';
    }
};

bool lwo(const std::filesystem::path& file, const ExportModel& model, std::string& err) {
    Iff form, tags, layer, points, faces, surfaceTags, uvs, surfaces, clips;
    form.data = "LWO2";
    faces.data = "FACE";
    surfaceTags.data = "SURF";
    uvs.data = "TXUV";
    uvs.u16(2);
    uvs.name("uv");
    layer.u16(0);
    layer.u16(0);
    for (int i = 0; i < 3; ++i) layer.f32(0);
    layer.name("model");

    size_t base = 0, face = 0, clip = 0;
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        const std::string surface = "mat" + std::to_string(m);
        tags.name(surface);
        for (size_t i = 0; i < p.positions.size(); ++i) {
            const ExportVec v = mirrorZ(p.positions[i]); // left-handed
            points.f32(v.x);
            points.f32(v.y);
            points.f32(v.z);
            uvs.index(base + i);
            uvs.f32(p.uvs[i].x);
            uvs.f32(p.uvs[i].y);
        }
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3, ++face) {
            faces.u16(3);
            for (const size_t k : {0, 2, 1}) faces.index(base + p.indices[i + k]);
            surfaceTags.index(face);
            surfaceTags.u16(m);
        }
        base += p.positions.size();

        Iff body, color;
        body.name(surface);
        body.name("");
        color.f32(p.r);
        color.f32(p.g);
        color.f32(p.b);
        color.u16(0);
        body.sub("COLR", color);
        if (!p.texture.empty()) {
            Iff still, clipBody, header, channel, projection, image, map, block;
            still.name(p.texture);
            clipBody.u32(++clip);
            clipBody.sub("STIL", still);
            clips.chunk("CLIP", clipBody);
            header.name("\x80");
            channel.data = "COLR";
            header.sub("CHAN", channel);
            block.sub("IMAP", header);
            projection.u16(5); // by UV map
            block.sub("PROJ", projection);
            image.index(clip);
            block.sub("IMAG", image);
            map.name("uv");
            block.sub("VMAP", map);
            body.sub("BLOK", block);
        }
        surfaces.chunk("SURF", body);
    }
    form.chunk("TAGS", tags);
    form.data += clips.data;
    form.chunk("LAYR", layer);
    form.chunk("PNTS", points);
    form.chunk("VMAP", uvs);
    form.chunk("POLS", faces);
    form.chunk("PTAG", surfaceTags);
    form.data += surfaces.data;

    Iff out;
    out.data = "FORM";
    out.u32(form.data.size());
    out.data += form.data;
    return saveBytes(file, out.data, err);
}

// LightWave scene: a text file that loads the object written beside it.
bool lws(const std::filesystem::path& file, const ExportModel& model, std::string& err) {
    std::filesystem::path object = file;
    object.replace_extension(".lwo");
    const std::string text = "LWSC\n3\n\nFirstFrame 0\nLastFrame 1\nFramesPerSecond 30\n\nLoadObjectLayer 1 " +
                             object.filename().u8string() + "\n";
    return lwo(object, model, err) && saveBytes(file, text, err);
}

// Quick3D object or scene. Its textures are raw pixels inside the file, so only colours are written.
bool q3d(const std::filesystem::path& file, const ExportModel& model, bool scene, std::string& err) {
    Bytes out;
    out.data = scene ? "quick3Ds30" : "quick3Do30";
    out.u32(model.parts.size());
    out.u32(model.parts.size());
    out.u32(0);
    out.u8('m');
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        const size_t faces = p.indices.size() / 3;
        out.u32(p.positions.size());
        for (const ExportVec& v : p.positions) out.vec(v);
        out.u32(faces);
        for (size_t f = 0; f < faces; ++f) out.u16(3);
        for (const uint32_t i : p.indices) out.u32(i);
        for (size_t f = 0; f < faces; ++f) out.u32(m);
        out.u32(p.normals.size());
        for (const ExportVec& n : p.normals) out.vec(n);
        out.u32(0); // texture coordinates
        out.data.append(36, '\0');
    }
    out.u8('c');
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        const std::string name = "mat" + std::to_string(m);
        out.data.append(name.c_str(), name.size() + 1);
        for (const float v : {0.2f, 0.2f, 0.2f, p.r, p.g, p.b, 0.2f, 0.2f, 0.2f, 0.0f}) out.f32(v);
        out.u32(0xFFFFFFFFu);
    }
    return saveBytes(file, out.data, err);
}

// Silo: tagged chunks; texts are UTF-16 and include their terminator.
void sibChunk(Bytes& out, const char* tag, const Bytes& body) {
    out.data.append(tag, 4);
    out.u32(body.data.size());
    out.data += body.data;
}
Bytes sibText(const std::string& text) {
    Bytes b;
    for (const char c : text) b.u16(static_cast<unsigned char>(c));
    b.u16(0);
    return b;
}

bool sib(const std::filesystem::path& file, const ExportModel& model, std::string& err) {
    Bytes out, head;
    head.u32(1);
    sibChunk(out, "HEAD", head);
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        Bytes mat;
        const float colors[4][3] = {{p.r, p.g, p.b}, {0.2f, 0.2f, 0.2f}, {0.2f, 0.2f, 0.2f}, {0, 0, 0}};
        for (const auto& c : colors) {
            for (const float v : c) mat.f32(v);
            mat.u32(0);
        }
        mat.u32(10);
        for (const std::string& text : {"mat" + std::to_string(m), p.texture}) {
            const Bytes wide = text.empty() ? Bytes() : sibText(text);
            mat.u32(wide.data.size());
            mat.data += wide.data;
        }
        sibChunk(out, "MATR", mat);
    }
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        Bytes verts, faces, uvs, assign, axis, shape;
        for (const ExportVec& v : p.positions) verts.vec(v);
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            faces.u32(3);
            uvs.u32(i / 3);
            uvs.u32(3);
            for (size_t k = 0; k < 3; ++k) {
                const uint32_t index = p.indices[i + k];
                faces.u32(index);
                uvs.f32(p.uvs[index].x);
                uvs.f32(p.uvs[index].y);
            }
        }
        assign.u32(0);
        assign.u32(m);
        for (const float v : {0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f}) axis.f32(v);
        sibChunk(shape, "SNAM", sibText("part" + std::to_string(m)));
        sibChunk(shape, "AXIS", axis);
        sibChunk(shape, "VRTS", verts);
        sibChunk(shape, "FACS", faces);
        sibChunk(shape, "FTVS", uvs);
        sibChunk(shape, "FAMA", assign);
        sibChunk(out, "SHAP", shape);
    }
    return saveBytes(file, out.data, err);
}

} // namespace

bool writeChunkExtra(const std::string& ext, const std::filesystem::path& file, const ExportModel& model,
                     std::string& err) {
    if (ext == ".q3o" || ext == ".q3s") return q3d(file, model, ext == ".q3s", err);
    if (ext == ".sib") return sib(file, model, err);
    if (ext == ".iqm") return iqm(file, model, err);
    if (ext == ".b3d") return b3d(file, model, err);
    if (ext == ".lwo") return lwo(file, model, err);
    if (ext == ".lws") return lws(file, model, err);
    err = "Unsupported output format: " + ext;
    return false;
}

} // namespace pv::convert_detail
