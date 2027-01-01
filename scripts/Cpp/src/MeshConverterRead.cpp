#include "MeshConverterInternal.h"

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <tuple>

namespace fs = std::filesystem;

namespace pv::convert_detail {

bool readFileBytes(const std::string& path, std::vector<char>& out, std::string& err) {
    std::ifstream f(fs::u8path(path), std::ios::binary);
    if (!f) {
        err = "Cannot open " + path;
        return false;
    }
    f.seekg(0, std::ios::end);
    const std::streamoff n = f.tellg();
    f.seekg(0, std::ios::beg);
    if (n < 0) {
        err = "Cannot read " + path;
        return false;
    }
    out.resize(static_cast<size_t>(n));
    if (n > 0 && !f.read(out.data(), n)) {
        err = "Cannot read " + path;
        return false;
    }
    return true;
}

namespace {

// Splits an OBJ face token "v", "v/vt", "v//vn" or "v/vt/vn" into 0-based indices (-1 = absent).
bool parseObjFaceToken(const std::string& tok, int vCount, int vtCount, int vnCount,
                       int& vi, int& ti, int& ni) {
    int parts[3] = {0, 0, 0};
    bool present[3] = {false, false, false};
    size_t pos = 0;
    for (int k = 0; k < 3; ++k) {
        const size_t slash = tok.find('/', pos);
        const std::string field = tok.substr(pos, slash == std::string::npos ? std::string::npos : slash - pos);
        if (!field.empty()) {
            parts[k] = std::atoi(field.c_str());
            present[k] = true;
        }
        if (slash == std::string::npos) break;
        pos = slash + 1;
    }
    auto resolve = [](int raw, int count) -> int {
        if (raw > 0) return raw - 1;
        if (raw < 0) return count + raw;
        return -2; // invalid (OBJ indices are 1-based and 0 is not allowed)
    };
    vi = resolve(parts[0], vCount);
    if (vi < 0 || vi >= vCount) return false;
    ti = -1;
    ni = -1;
    if (present[1]) {
        ti = resolve(parts[1], vtCount);
        if (ti < 0 || ti >= vtCount) return false;
    }
    if (present[2]) {
        ni = resolve(parts[2], vnCount);
        if (ni < 0 || ni >= vnCount) return false;
    }
    return true;
}

} // namespace

bool readObj(const std::string& path, FlatMesh& out, std::string& err) {
    std::vector<char> data;
    if (!readFileBytes(path, data, err)) return false;
    std::istringstream in(std::string(data.begin(), data.end()));

    std::vector<Vec3> v, vn;
    std::vector<Vec2> vt;
    std::map<std::tuple<int, int, int>, uint32_t> cache;
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        std::string tag;
        ls >> tag;
        if (tag == "v") {
            Vec3 p;
            ls >> p.x >> p.y >> p.z;
            v.push_back(p);
        } else if (tag == "vn") {
            Vec3 n;
            ls >> n.x >> n.y >> n.z;
            vn.push_back(n);
        } else if (tag == "vt") {
            Vec2 t;
            ls >> t.x >> t.y;
            t.y = 1.0f - t.y; // OBJ has v = 0 at the bottom; FlatMesh follows glTF (top)
            vt.push_back(t);
        } else if (tag == "f") {
            std::vector<uint32_t> corners;
            std::string tok;
            while (ls >> tok) {
                int vi = 0, ti = -1, ni = -1;
                if (!parseObjFaceToken(tok, static_cast<int>(v.size()), static_cast<int>(vt.size()),
                                       static_cast<int>(vn.size()), vi, ti, ni)) {
                    err = "OBJ face index out of range: " + tok;
                    return false;
                }
                const auto key = std::make_tuple(vi, ti, ni);
                auto it = cache.find(key);
                if (it == cache.end()) {
                    const uint32_t idx = static_cast<uint32_t>(out.positions.size());
                    out.positions.push_back(v[static_cast<size_t>(vi)]);
                    out.normals.push_back(ni >= 0 ? vn[static_cast<size_t>(ni)] : Vec3{0.0f, 0.0f, 0.0f});
                    out.uvs.push_back(ti >= 0 ? vt[static_cast<size_t>(ti)] : Vec2{0.0f, 0.0f});
                    if (ni >= 0) out.hasNormals = true;
                    if (ti >= 0) out.hasUVs = true;
                    it = cache.emplace(key, idx).first;
                }
                corners.push_back(it->second);
            }
            // Fan triangulation for polygons with more than three corners.
            for (size_t k = 1; k + 1 < corners.size(); ++k) {
                out.indices.push_back(corners[0]);
                out.indices.push_back(corners[k]);
                out.indices.push_back(corners[k + 1]);
            }
        }
    }
    if (out.indices.empty()) {
        err = "OBJ contains no faces: " + path;
        return false;
    }
    return true;
}

namespace {

std::string lowerAscii(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

uint32_t readLe32(const char* p) {
    uint32_t v = 0;
    std::memcpy(&v, p, 4);
    return v;
}

float readLeFloat(const char* p) {
    float f = 0.0f;
    std::memcpy(&f, p, 4);
    return f;
}

} // namespace

bool readStl(const std::string& path, FlatMesh& out, std::string& err) {
    std::vector<char> data;
    if (!readFileBytes(path, data, err)) return false;

    // Binary STL: 80-byte header, uint32 triangle count, then 50 bytes per triangle.
    if (data.size() >= 84) {
        const uint64_t count = readLe32(data.data() + 80);
        // Some exporters append bytes after the last triangle. A text file starts with "solid".
        const bool isText = lowerAscii(std::string(data.data(), 5)) == "solid";
        if (84 + 50 * count == data.size() || (!isText && count > 0 && 84 + 50 * count < data.size())) {
            out.hasNormals = true;
            for (uint64_t t = 0; t < count; ++t) {
                const char* rec = data.data() + 84 + 50 * t;
                const Vec3 n{readLeFloat(rec), readLeFloat(rec + 4), readLeFloat(rec + 8)};
                for (int c = 0; c < 3; ++c) {
                    const char* p = rec + 12 + 12 * c;
                    out.positions.push_back({readLeFloat(p), readLeFloat(p + 4), readLeFloat(p + 8)});
                    out.normals.push_back(n);
                    out.uvs.push_back({0.0f, 0.0f});
                    out.indices.push_back(static_cast<uint32_t>(out.positions.size() - 1));
                }
            }
            return true;
        }
    }

    // ASCII STL: "facet normal nx ny nz", "vertex x y z" lines.
    std::istringstream in(std::string(data.begin(), data.end()));
    std::string word;
    Vec3 normal{0.0f, 0.0f, 0.0f};
    while (in >> word) {
        word = lowerAscii(word); // keywords are written in either case
        if (word == "normal") {
            in >> normal.x >> normal.y >> normal.z;
            out.hasNormals = true;
        } else if (word == "vertex") {
            Vec3 p;
            in >> p.x >> p.y >> p.z;
            out.positions.push_back(p);
            out.normals.push_back(normal);
            out.uvs.push_back({0.0f, 0.0f});
            out.indices.push_back(static_cast<uint32_t>(out.positions.size() - 1));
        }
    }
    if (out.indices.empty() || out.indices.size() % 3 != 0) {
        err = "STL contains no complete triangles: " + path;
        return false;
    }
    return true;
}

} // namespace pv::convert_detail
