#include "ExportInternal.h"

#include <QByteArray>

namespace pv::convert_detail {
namespace {

uint32_t argb(float r, float g, float b) {
    const auto byte = [](float v) { return static_cast<uint32_t>(std::fmin(std::fmax(v, 0.0f), 1.0f) * 255.0f + 0.5f); };
    return 0xFF000000u | (byte(r) << 16) | (byte(g) << 8) | byte(b);
}

std::string xgl(const ExportModel& model) {
    auto out = textStream();
    out << "<WORLD>\n";
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        out << "<MESH ID=\"" << m << "\">\n<MAT ID=\"" << m << "\"><AMB>0.2 , 0.2 , 0.2</AMB><DIFF>" << p.r << " , " << p.g
            << " , " << p.b << "</DIFF></MAT>\n";
        for (size_t i = 0; i < p.positions.size(); ++i) {
            const ExportVec& v = p.positions[i];
            const ExportVec& n = p.normals[i];
            out << "<P ID=\"" << i << "\">" << v.x << " , " << v.y << " , " << v.z << "</P><N ID=\"" << i << "\">" << n.x
                << " , " << n.y << " , " << n.z << "</N><TC ID=\"" << i << "\">" << p.uvs[i].x << " , " << p.uvs[i].y
                << "</TC>\n";
        }
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            out << "<F><MATREF>" << m << "</MATREF>";
            for (size_t k = 0; k < 3; ++k) {
                const uint32_t index = p.indices[i + k];
                out << "<FV" << k + 1 << "><PREF>" << index << "</PREF><NREF>" << index << "</NREF><TCREF>" << index
                    << "</TCREF></FV" << k + 1 << ">";
            }
            out << "</F>\n";
        }
        out << "</MESH>\n";
    }
    out << "<OBJECT>\n";
    for (size_t m = 0; m < model.parts.size(); ++m) out << "<MESHREF>" << m << "</MESHREF>\n";
    out << "</OBJECT>\n</WORLD>\n";
    return out.str();
}

std::string irrmesh(const ExportModel& model) {
    auto out = textStream();
    out << "<?xml version=\"1.0\"?>\n<mesh xmlns=\"http://irrlicht.sourceforge.net/IRRMESH_09_2007\" version=\"1.0\">\n";
    for (const ExportPart& p : model.parts) {
        const uint32_t color = argb(p.r, p.g, p.b);
        out << "<buffer>\n<material>\n<enum name=\"Type\" value=\"solid\"/>\n<color name=\"Diffuse\" value=\"" << std::hex
            << color << std::dec << "\"/>\n";
        if (!p.texture.empty()) out << "<texture name=\"Texture1\" value=\"" << p.texture << "\"/>\n";
        out << "</material>\n<vertices type=\"standard\" vertexCount=\"" << p.positions.size() << "\">\n";
        for (size_t i = 0; i < p.positions.size(); ++i) {
            const ExportVec& v = p.positions[i];
            const ExportVec& n = p.normals[i];
            out << v.x << ' ' << v.y << ' ' << v.z << ' ' << n.x << ' ' << n.y << ' ' << n.z << ' ' << std::hex << color
                << std::dec << ' ' << p.uvs[i].x << ' ' << 1.0f - p.uvs[i].y << '\n';
        }
        out << "</vertices>\n<indices indexCount=\"" << p.indices.size() << "\">\n";
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            out << p.indices[i] << ' ' << p.indices[i + 1] << ' ' << p.indices[i + 2] << '\n';
        }
        out << "</indices>\n</buffer>\n";
    }
    out << "</mesh>\n";
    return out.str();
}

std::string irr(const std::string& meshFile) {
    return "<?xml version=\"1.0\"?>\n<irr_scene>\n<node type=\"mesh\">\n<attributes>\n"
           "<string name=\"Name\" value=\"model\"/>\n<string name=\"Mesh\" value=\"" + meshFile +
           "\"/>\n</attributes>\n</node>\n</irr_scene>\n";
}

std::string md5mesh(const ExportModel& model) {
    auto out = textStream();
    out << "MD5Version 10\ncommandline \"\"\n\nnumJoints 1\nnumMeshes " << model.parts.size()
        << "\n\njoints {\n\t\"root\" -1 ( 0 0 0 ) ( 0 0 0 )\n}\n";
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        out << "\nmesh {\n\tshader \"" << (p.texture.empty() ? "mat" + std::to_string(m) : p.texture)
            << "\"\n\tnumverts " << p.positions.size() << '\n';
        for (size_t i = 0; i < p.positions.size(); ++i) {
            out << "\tvert " << i << " ( " << p.uvs[i].x << ' ' << 1.0f - p.uvs[i].y << " ) " << i << " 1\n";
        }
        out << "\tnumtris " << p.indices.size() / 3 << '\n';
        for (size_t f = 0; f < p.indices.size() / 3; ++f) {
            out << "\ttri " << f << ' ' << p.indices[3 * f] << ' ' << p.indices[3 * f + 2] << ' ' << p.indices[3 * f + 1]
                << '\n';
        }
        out << "\tnumweights " << p.positions.size() << '\n';
        for (size_t i = 0; i < p.positions.size(); ++i) {
            const ExportVec v = toZUp(p.positions[i]);
            out << "\tweight " << i << " 0 1 ( " << v.x << ' ' << v.y << ' ' << v.z << " )\n";
        }
        out << "}\n";
    }
    return out.str();
}

std::string cob(const ExportModel& model) {
    auto out = textStream();
    out << "Caligari V00.01ALH             \n";
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        const size_t faces = p.indices.size() / 3;
        auto body = textStream();
        body << "Name part" << m << "\ncenter 0 0 0\nx axis 1 0 0\ny axis 0 1 0\nz axis 0 0 1\nTransform\n"
             << "1 0 0 0\n0 1 0 0\n0 0 1 0\n0 0 0 1\nWorld Vertices " << p.positions.size() << '\n';
        for (const ExportVec& v : p.positions) body << v.x << ' ' << v.y << ' ' << v.z << '\n';
        body << "Texture Vertices " << p.uvs.size() << '\n';
        for (const ExportVec& t : p.uvs) body << t.x << ' ' << t.y << '\n';
        body << "Faces " << faces << '\n';
        for (size_t f = 0; f < faces; ++f) {
            body << "Face verts 3 flags 0 mat 0\n";
            for (const size_t k : {0, 2, 1}) {
                const uint32_t index = p.indices[3 * f + k];
                body << '<' << index << ',' << index << "> ";
            }
            body << '\n';
        }
        const std::string text = body.str();
        out << "PolH V0.08 Id " << 1000 + m << " Parent 0 Size " << text.size() << '\n' << text;
        auto material = textStream();
        material << "mat# 0\nshader: phong  facet: auto32\nrgb " << p.r << ',' << p.g << ',' << p.b
                 << "\nalpha 1  ka 0.1  ks 0.1  exp 0  ior 1\n";
        const std::string mat = material.str();
        out << "Mat1 V0.06 Id " << 2000 + m << " Parent " << 1000 + m << " Size " << mat.size() << '\n' << mat;
    }
    out << "END  V1.00 Id 0 Parent 0 Size        0\n";
    return out.str();
}

} // namespace

bool writeSceneExtra(const std::string& ext, const std::filesystem::path& file, const ExportModel& model,
                     std::string& err) {
    if (ext == ".xgl") return saveBytes(file, xgl(model), err);
    if (ext == ".zgl") {
        const std::string text = xgl(model);
        const QByteArray packed = qCompress(QByteArray::fromStdString(text)); // 4-byte length + zlib
        return saveBytes(file, packed.mid(4).toStdString(), err);
    }
    if (ext == ".irrmesh") return saveBytes(file, irrmesh(model), err);
    if (ext == ".irr") {
        std::filesystem::path mesh = file;
        mesh.replace_extension(".irrmesh");
        return saveBytes(mesh, irrmesh(model), err) && saveBytes(file, irr(mesh.filename().u8string()), err);
    }
    if (ext == ".md5mesh") return saveBytes(file, md5mesh(model), err);
    if (ext == ".cob") return saveBytes(file, cob(model), err);
    err = "Unsupported output format: " + ext;
    return false;
}

} // namespace pv::convert_detail
