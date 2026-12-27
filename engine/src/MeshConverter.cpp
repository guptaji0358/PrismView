#include "MeshConverter.h"
#include "MeshConverterInternal.h"
#include "ModelLoader.h"

#include <algorithm>
#include <cctype>
#include <filesystem>

namespace fs = std::filesystem;

namespace pv {

using namespace convert_detail;

namespace {

std::string lowerExtension(const std::string& path) {
    std::string ext = fs::u8path(path).extension().u8string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return ext;
}

// Flattens every mesh of a loaded scene into one world-space triangle mesh (rest pose).
bool flattenScene(const SceneModel& model, FlatMesh& out, std::string& err) {
    const std::vector<Mat4> worlds = model.evaluateNodeWorldMatrices(-1, 0.0f);
    for (const MeshData& mesh : model.meshes) {
        const Mat4 xf = (mesh.nodeIndex >= 0 && static_cast<size_t>(mesh.nodeIndex) < worlds.size())
            ? worlds[static_cast<size_t>(mesh.nodeIndex)]
            : Mat4::identity();
        const uint32_t base = static_cast<uint32_t>(out.positions.size());
        for (const Vertex& v : mesh.vertices) {
            out.positions.push_back(xf.transformPoint(v.position));
            out.normals.push_back(xf.transformDirection(v.normal).normalized());
            out.uvs.push_back(v.uv);
        }
        for (uint32_t idx : mesh.indices) {
            if (idx >= mesh.vertices.size()) {
                err = "Mesh '" + mesh.name + "' has an index out of range";
                return false;
            }
            out.indices.push_back(base + idx);
        }
    }
    out.hasNormals = !out.normals.empty();
    out.hasUVs = !out.uvs.empty();
    return true;
}

} // namespace

bool MeshConverter::isReadableExtension(const std::string& path) {
    const std::string ext = lowerExtension(path);
    return ext == ".obj" || ext == ".stl" || ext == ".ply" || ext == ".gltf" || ext == ".glb" || ext == ".fbx";
}

bool MeshConverter::isWritableExtension(const std::string& path) {
    const std::string ext = lowerExtension(path);
    return ext == ".obj" || ext == ".stl" || ext == ".ply" || ext == ".glb";
}

std::string MeshConverter::supportedFormatsText() {
    return "Read: OBJ, STL, PLY, glTF, GLB, FBX. Write: OBJ, STL, PLY, GLB.";
}

ConvertResult MeshConverter::convert(const std::string& inputPath, const std::string& outputPath) {
    ConvertResult result;
    if (!isReadableExtension(inputPath)) {
        result.error = "Unsupported input format: " + inputPath + ". " + supportedFormatsText();
        return result;
    }
    if (!isWritableExtension(outputPath)) {
        result.error = "Unsupported output format: " + outputPath + ". " + supportedFormatsText();
        return result;
    }

    FlatMesh mesh;
    const std::string inExt = lowerExtension(inputPath);
    if (inExt == ".obj") {
        if (!readObj(inputPath, mesh, result.error)) return result;
    } else if (inExt == ".stl") {
        if (!readStl(inputPath, mesh, result.error)) return result;
    } else if (inExt == ".ply") {
        if (!readPly(inputPath, mesh, result.error)) return result;
    } else {
        LoadResult loaded = ModelLoader::loadFromFile(inputPath);
        if (!loaded.ok || !loaded.model) {
            result.error = loaded.error.empty() ? "Failed to load " + inputPath : loaded.error;
            return result;
        }
        if (!flattenScene(*loaded.model, mesh, result.error)) return result;
    }

    if (mesh.indices.empty() || mesh.indices.size() % 3 != 0) {
        result.error = "Input has no triangles: " + inputPath;
        return result;
    }

    const std::string outExt = lowerExtension(outputPath);
    bool wrote = false;
    if (outExt == ".obj") wrote = writeObj(outputPath, mesh, result.error);
    else if (outExt == ".stl") wrote = writeStl(outputPath, mesh, result.error);
    else if (outExt == ".ply") wrote = writePly(outputPath, mesh, result.error);
    else if (outExt == ".glb") wrote = writeGlb(outputPath, mesh, result.error);
    if (!wrote) return result;

    result.ok = true;
    result.vertexCount = mesh.positions.size();
    result.triangleCount = mesh.indices.size() / 3;
    return result;
}

} // namespace pv
