#include "MeshConverterInternal.h"

#include <cstring>
#include <sstream>

namespace pv::convert_detail {

namespace {

enum class PlyType { Int8, UInt8, Int16, UInt16, Int32, UInt32, Float32, Float64, Unknown };

PlyType parsePlyType(const std::string& t) {
    if (t == "char" || t == "int8") return PlyType::Int8;
    if (t == "uchar" || t == "uint8") return PlyType::UInt8;
    if (t == "short" || t == "int16") return PlyType::Int16;
    if (t == "ushort" || t == "uint16") return PlyType::UInt16;
    if (t == "int" || t == "int32") return PlyType::Int32;
    if (t == "uint" || t == "uint32") return PlyType::UInt32;
    if (t == "float" || t == "float32") return PlyType::Float32;
    if (t == "double" || t == "float64") return PlyType::Float64;
    return PlyType::Unknown;
}

size_t plyTypeSize(PlyType t) {
    switch (t) {
        case PlyType::Int8: case PlyType::UInt8: return 1;
        case PlyType::Int16: case PlyType::UInt16: return 2;
        case PlyType::Int32: case PlyType::UInt32: case PlyType::Float32: return 4;
        case PlyType::Float64: return 8;
        default: return 0;
    }
}

struct PlyProperty {
    std::string name;
    PlyType type = PlyType::Unknown;
    bool isList = false;
    PlyType countType = PlyType::Unknown;
};

struct PlyElement {
    std::string name;
    size_t count = 0;
    std::vector<PlyProperty> props;
};

// Reads one value of the given type from a binary little-endian buffer.
double readBinary(const char*& p, PlyType t) {
    double v = 0.0;
    switch (t) {
        case PlyType::Int8: { int8_t x; std::memcpy(&x, p, 1); v = x; break; }
        case PlyType::UInt8: { uint8_t x; std::memcpy(&x, p, 1); v = x; break; }
        case PlyType::Int16: { int16_t x; std::memcpy(&x, p, 2); v = x; break; }
        case PlyType::UInt16: { uint16_t x; std::memcpy(&x, p, 2); v = x; break; }
        case PlyType::Int32: { int32_t x; std::memcpy(&x, p, 4); v = x; break; }
        case PlyType::UInt32: { uint32_t x; std::memcpy(&x, p, 4); v = x; break; }
        case PlyType::Float32: { float x; std::memcpy(&x, p, 4); v = x; break; }
        case PlyType::Float64: { double x; std::memcpy(&x, p, 8); v = x; break; }
        default: break;
    }
    p += plyTypeSize(t);
    return v;
}

} // namespace

bool readPly(const std::string& path, FlatMesh& out, std::string& err) {
    std::vector<char> data;
    if (!readFileBytes(path, data, err)) return false;

    // Header ends at the line "end_header".
    const std::string text(data.begin(), data.end());
    const size_t endPos = text.find("end_header");
    if (endPos == std::string::npos) {
        err = "PLY header missing end_header: " + path;
        return false;
    }
    size_t bodyStart = text.find('\n', endPos);
    if (bodyStart == std::string::npos) {
        err = "PLY header is incomplete: " + path;
        return false;
    }
    ++bodyStart;

    std::istringstream header(text.substr(0, endPos));
    std::string line;
    std::string format;
    std::vector<PlyElement> elements;
    while (std::getline(header, line)) {
        std::istringstream ls(line);
        std::string tag;
        ls >> tag;
        if (tag == "format") {
            ls >> format;
        } else if (tag == "element") {
            PlyElement el;
            ls >> el.name >> el.count;
            elements.push_back(el);
        } else if (tag == "property" && !elements.empty()) {
            PlyProperty prop;
            std::string a, b, c;
            ls >> a;
            if (a == "list") {
                prop.isList = true;
                ls >> b >> c >> prop.name;
                prop.countType = parsePlyType(b);
                prop.type = parsePlyType(c);
            } else {
                prop.type = parsePlyType(a);
                ls >> prop.name;
            }
            if (prop.type == PlyType::Unknown || (prop.isList && prop.countType == PlyType::Unknown)) {
                err = "Unsupported PLY property type in " + path;
                return false;
            }
            elements.back().props.push_back(prop);
        }
    }
    const bool ascii = format == "ascii";
    if (!ascii && format != "binary_little_endian") {
        err = "Unsupported PLY format '" + format + "' (only ascii and binary_little_endian)";
        return false;
    }

    // Value source: either text tokens or binary bytes.
    const char* bin = data.data() + bodyStart;
    const char* binEnd = data.data() + data.size();
    std::istringstream asciiIn(ascii ? text.substr(bodyStart) : std::string());
    auto next = [&](PlyType t, double& v) -> bool {
        if (ascii) {
            return static_cast<bool>(asciiIn >> v);
        }
        if (bin + plyTypeSize(t) > binEnd) return false;
        v = readBinary(bin, t);
        return true;
    };

    std::vector<uint32_t> face;
    for (const PlyElement& el : elements) {
        const bool isVertex = el.name == "vertex";
        const bool isFace = el.name == "face";
        if (el.props.empty()) continue; // no data per row: a huge count would only spin
        for (size_t r = 0; r < el.count; ++r) {
            Vec3 pos{0.0f, 0.0f, 0.0f}, nrm{0.0f, 0.0f, 0.0f};
            Vec2 uv{0.0f, 0.0f};
            bool hasN = false, hasUV = false;
            for (const PlyProperty& prop : el.props) {
                if (prop.isList) {
                    double cnt = 0.0;
                    if (!next(prop.countType, cnt)) { err = "PLY data ends early: " + path; return false; }
                    if (!(cnt >= 0.0 && cnt <= 1e6)) { err = "PLY list length is not valid: " + path; return false; }
                    face.clear();
                    for (size_t k = 0; k < static_cast<size_t>(cnt); ++k) {
                        double idx = 0.0;
                        if (!next(prop.type, idx)) { err = "PLY data ends early: " + path; return false; }
                        face.push_back(static_cast<uint32_t>(idx));
                    }
                    if (isFace && (prop.name == "vertex_indices" || prop.name == "vertex_index")) {
                        for (size_t k = 1; k + 1 < face.size(); ++k) {
                            out.indices.push_back(face[0]);
                            out.indices.push_back(face[k]);
                            out.indices.push_back(face[k + 1]);
                        }
                    }
                    continue;
                }
                double v = 0.0;
                if (!next(prop.type, v)) { err = "PLY data ends early: " + path; return false; }
                const std::string& n = prop.name;
                if (isVertex) {
                    if (n == "x") pos.x = static_cast<float>(v);
                    else if (n == "y") pos.y = static_cast<float>(v);
                    else if (n == "z") pos.z = static_cast<float>(v);
                    else if (n == "nx") { nrm.x = static_cast<float>(v); hasN = true; }
                    else if (n == "ny") { nrm.y = static_cast<float>(v); hasN = true; }
                    else if (n == "nz") { nrm.z = static_cast<float>(v); hasN = true; }
                    else if (n == "u" || n == "s" || n == "texture_u") { uv.x = static_cast<float>(v); hasUV = true; }
                    else if (n == "v" || n == "t" || n == "texture_v") { uv.y = static_cast<float>(v); hasUV = true; }
                }
            }
            if (isVertex) {
                if (hasUV) uv.y = 1.0f - uv.y; // PLY has v = 0 at the bottom, like OBJ
                out.positions.push_back(pos);
                out.normals.push_back(nrm);
                out.uvs.push_back(uv);
                if (hasN) out.hasNormals = true;
                if (hasUV) out.hasUVs = true;
            }
        }
    }
    if (out.indices.empty() || out.indices.size() % 3 != 0) {
        err = "PLY contains no faces: " + path;
        return false;
    }
    return true;
}

} // namespace pv::convert_detail
