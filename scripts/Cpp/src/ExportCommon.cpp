#include "ExportBytes.h"

#include <set>

namespace pv::convert_detail {

bool isExtraOutput(const std::string& ext) {
    static const std::set<std::string> extra = {".ter", ".hmp", ".ifc", ".pmx", ".ndo", ".sib", ".q3s", ".q3o", ".lws", ".lwo", ".b3d", ".iqm", ".off", ".ac", ".nff", ".ase", ".dxf", ".smd", ".amf",
                                              ".xgl", ".zgl", ".irrmesh", ".irr", ".md5mesh", ".cob",
                                              ".md2", ".ms3d",
                                              ".md3", ".mdc", ".mdl"};
    return extra.count(ext) != 0;
}

bool writeExtra(const std::string& ext, const std::filesystem::path& file, const ExportModel& model,
                std::string& err) {
    static const std::set<std::string> scene = {".xgl", ".zgl", ".irrmesh", ".irr", ".md5mesh", ".cob"};
    if (scene.count(ext) != 0) return writeSceneExtra(ext, file, model, err);
    static const std::set<std::string> binary = {".md2", ".ms3d", ".md3", ".mdc", ".mdl"};
    if (binary.count(ext) != 0) return writeBinaryExtra(ext, file, model, err);
    if (ext == ".ter" || ext == ".hmp") return writeTerrainExtra(ext, file, model, err);
    if (ext == ".pmx" || ext == ".ndo") return writeMiscExtra(ext, file, model, err);
    if (ext == ".ifc") return writeIfc(file, model, err);
    static const std::set<std::string> chunked = {".sib", ".q3s", ".q3o", ".lws", ".lwo", ".b3d", ".iqm", ".none"};
    if (chunked.count(ext) != 0) return writeChunkExtra(ext, file, model, err);
    return writeTextExtra(ext, file, model, err);
}

} // namespace pv::convert_detail
