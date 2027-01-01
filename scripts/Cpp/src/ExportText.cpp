#include "ExportInternal.h"

namespace pv::convert_detail {
namespace {

std::string off(const ExportModel& model) {
    size_t vertices = 0, faces = 0;
    for (const ExportPart& p : model.parts) {
        vertices += p.positions.size();
        faces += p.indices.size() / 3;
    }
    auto out = textStream();
    out << "OFF\n" << vertices << ' ' << faces << " 0\n";
    for (const ExportPart& p : model.parts) {
        for (const ExportVec& v : p.positions) out << v.x << ' ' << v.y << ' ' << v.z << '\n';
    }
    size_t base = 0;
    for (const ExportPart& p : model.parts) {
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            out << "3 " << base + p.indices[i] << ' ' << base + p.indices[i + 1] << ' ' << base + p.indices[i + 2]
                << '\n';
        }
        base += p.positions.size();
    }
    return out.str();
}

std::string ac(const ExportModel& model) {
    auto out = textStream();
    out << "AC3Db\n";
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        out << "MATERIAL \"mat" << m << "\" rgb " << p.r << ' ' << p.g << ' ' << p.b
            << " amb 0.2 0.2 0.2 emis 0 0 0 spec 0.2 0.2 0.2 shi 10 trans 0\n";
    }
    out << "OBJECT world\nkids " << model.parts.size() << '\n';
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        out << "OBJECT poly\nname \"part" << m << "\"\n";
        if (!p.texture.empty()) out << "texture \"" << p.texture << "\"\n";
        out << "numvert " << p.positions.size() << '\n';
        for (const ExportVec& v : p.positions) out << v.x << ' ' << v.y << ' ' << v.z << '\n';
        out << "numsurf " << p.indices.size() / 3 << '\n';
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            out << "SURF 0x10\nmat " << m << "\nrefs 3\n";
            for (size_t k = 0; k < 3; ++k) {
                const uint32_t index = p.indices[i + k];
                out << index << ' ' << p.uvs[index].x << ' ' << p.uvs[index].y << '\n';
            }
        }
        out << "kids 0\n";
    }
    return out.str();
}

std::string nff(const ExportModel& model) {
    auto out = textStream();
    for (const ExportPart& p : model.parts) {
        out << "f " << p.r << ' ' << p.g << ' ' << p.b << " 0.8 0.2 10 0 1\n";
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            out << "pp 3\n";
            for (const size_t k : {0, 2, 1}) { // NFF faces are clockwise
                const ExportVec& v = p.positions[p.indices[i + k]];
                const ExportVec& n = p.normals[p.indices[i + k]];
                out << v.x << ' ' << v.y << ' ' << v.z << ' ' << n.x << ' ' << n.y << ' ' << n.z << '\n';
            }
        }
    }
    return out.str();
}

std::string ase(const ExportModel& model) {
    auto out = textStream();
    out << "*3DSMAX_ASCIIEXPORT\t200\n*MATERIAL_LIST {\n*MATERIAL_COUNT " << model.parts.size() << '\n';
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        out << "*MATERIAL " << m << " {\n*MATERIAL_NAME \"mat" << m << "\"\n*MATERIAL_DIFFUSE " << p.r << ' ' << p.g
            << ' ' << p.b << '\n';
        if (!p.texture.empty()) out << "*MAP_DIFFUSE {\n*BITMAP \"" << p.texture << "\"\n}\n";
        out << "}\n";
    }
    out << "}\n";
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        const size_t faces = p.indices.size() / 3;
        out << "*GEOMOBJECT {\n*NODE_NAME \"part" << m << "\"\n*MESH {\n*MESH_NUMVERTEX " << p.positions.size()
            << "\n*MESH_NUMFACES " << faces << "\n*MESH_VERTEX_LIST {\n";
        for (size_t i = 0; i < p.positions.size(); ++i) {
            const ExportVec v = toZUp(p.positions[i]);
            out << "*MESH_VERTEX " << i << ' ' << v.x << ' ' << v.y << ' ' << v.z << '\n';
        }
        out << "}\n*MESH_FACE_LIST {\n";
        for (size_t f = 0; f < faces; ++f) {
            out << "*MESH_FACE " << f << ": A: " << p.indices[3 * f] << " B: " << p.indices[3 * f + 1]
                << " C: " << p.indices[3 * f + 2] << " AB: 0 BC: 0 CA: 0 *MESH_SMOOTHING 1 *MESH_MTLID 0\n";
        }
        out << "}\n*MESH_NUMTVERTEX " << p.uvs.size() << "\n*MESH_TVERTLIST {\n";
        for (size_t i = 0; i < p.uvs.size(); ++i) {
            out << "*MESH_TVERT " << i << ' ' << p.uvs[i].x << ' ' << p.uvs[i].y << " 0\n";
        }
        out << "}\n*MESH_NUMTVFACES " << faces << "\n*MESH_TFACELIST {\n";
        for (size_t f = 0; f < faces; ++f) {
            out << "*MESH_TFACE " << f << ' ' << p.indices[3 * f] << ' ' << p.indices[3 * f + 1] << ' '
                << p.indices[3 * f + 2] << '\n';
        }
        out << "}\n}\n*MATERIAL_REF " << m << "\n}\n";
    }
    return out.str();
}

std::string dxf(const ExportModel& model) {
    auto out = textStream();
    out << "0\nSECTION\n2\nENTITIES\n";
    for (const ExportPart& p : model.parts) {
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            out << "0\n3DFACE\n8\n0\n";
            for (int corner = 0; corner < 4; ++corner) {
                const ExportVec v = toZUp(p.positions[p.indices[i + (corner < 3 ? corner : 2)]]);
                out << 10 + corner << '\n' << v.x << '\n' << 20 + corner << '\n' << v.y << '\n'
                    << 30 + corner << '\n' << v.z << '\n';
            }
        }
    }
    out << "0\nENDSEC\n0\nEOF\n";
    return out.str();
}

std::string smd(const ExportModel& model) {
    auto out = textStream();
    out << "version 1\nnodes\n0 \"root\" -1\nend\nskeleton\ntime 0\n0 0 0 0 0 0 0\nend\ntriangles\n";
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        const std::string material = p.texture.empty() ? "mat" + std::to_string(m) : p.texture;
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            out << material << '\n';
            for (size_t k = 0; k < 3; ++k) {
                const uint32_t index = p.indices[i + k];
                const ExportVec& v = p.positions[index];
                const ExportVec& n = p.normals[index];
                out << "0 " << v.x << ' ' << v.y << ' ' << v.z << ' ' << n.x << ' ' << n.y << ' ' << n.z << ' '
                    << p.uvs[index].x << ' ' << p.uvs[index].y << '\n';
            }
        }
    }
    out << "end\n";
    return out.str();
}

std::string amf(const ExportModel& model) {
    auto out = textStream();
    out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<amf unit=\"millimeter\">\n";
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        out << "<material id=\"" << m + 1 << "\"><color><r>" << p.r << "</r><g>" << p.g << "</g><b>" << p.b
            << "</b></color></material>\n";
    }
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        out << "<object id=\"" << m << "\"><mesh><vertices>\n";
        for (const ExportVec& v : p.positions) {
            out << "<vertex><coordinates><x>" << v.x << "</x><y>" << v.y << "</y><z>" << v.z
                << "</z></coordinates></vertex>\n";
        }
        out << "</vertices><volume materialid=\"" << m + 1 << "\">\n";
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            out << "<triangle><v1>" << p.indices[i] << "</v1><v2>" << p.indices[i + 1] << "</v2><v3>"
                << p.indices[i + 2] << "</v3></triangle>\n";
        }
        out << "</volume></mesh></object>\n";
    }
    out << "</amf>\n";
    return out.str();
}

} // namespace

bool writeTextExtra(const std::string& ext, const std::filesystem::path& file, const ExportModel& model,
                    std::string& err) {
    if (ext == ".off") return saveBytes(file, off(model), err);
    if (ext == ".ac") return saveBytes(file, ac(model), err);
    if (ext == ".nff") return saveBytes(file, nff(model), err);
    if (ext == ".ase") return saveBytes(file, ase(model), err);
    if (ext == ".dxf") return saveBytes(file, dxf(model), err);
    if (ext == ".smd") return saveBytes(file, smd(model), err);
    if (ext == ".amf") return saveBytes(file, amf(model), err);
    err = "Unsupported output format: " + ext;
    return false;
}

} // namespace pv::convert_detail
