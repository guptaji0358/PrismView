#include "ExportBytes.h"

namespace pv::convert_detail {

// IFC2X3: one building element per part, its surface as a set of triangle faces.
bool writeIfc(const std::filesystem::path& file, const ExportModel& model, std::string& err) {
    auto out = textStream();
    out << std::showpoint; // STEP reals need a decimal point
    int id = 0;
    const auto next = [&]() -> int {
        out << '#' << ++id << '=';
        return id;
    };
    const auto point = [&](const ExportVec& v) {
        const int n = next();
        out << "IFCCARTESIANPOINT((" << v.x << ',' << v.y << ',' << v.z << "));\n";
        return n;
    };
    const auto guid = [](size_t n) {
        std::string s = std::to_string(n);
        return "'" + std::string(22 - s.size(), '0') + s + "'";
    };

    out << "ISO-10303-21;\nHEADER;\nFILE_DESCRIPTION(('ViewDefinition [CoordinationView]'),'2;1');\n"
           "FILE_NAME('model.ifc','2000-01-01T00:00:00',(''),(''),'PrismView','PrismView','');\n"
           "FILE_SCHEMA(('IFC2X3'));\nENDSEC;\nDATA;\n";
    const int person = next();
    out << "IFCPERSON($,'PrismView',$,$,$,$,$,$);\n";
    const int organization = next();
    out << "IFCORGANIZATION($,'PrismView',$,$,$);\n";
    const int author = next();
    out << "IFCPERSONANDORGANIZATION(#" << person << ",#" << organization << ",$);\n";
    const int application = next();
    out << "IFCAPPLICATION(#" << organization << ",'1','PrismView','PrismView');\n";
    const int history = next();
    out << "IFCOWNERHISTORY(#" << author << ",#" << application << ",$,.ADDED.,$,$,$,0);\n";
    const std::string owner = ",#" + std::to_string(history);
    const int origin = point({0, 0, 0});
    const int axes = next();
    out << "IFCAXIS2PLACEMENT3D(#" << origin << ",$,$);\n";
    const int context = next();
    out << "IFCGEOMETRICREPRESENTATIONCONTEXT($,'Model',3,1.E-05,#" << axes << ",$);\n";
    const int metre = next();
    out << "IFCSIUNIT(*,.LENGTHUNIT.,$,.METRE.);\n";
    const int radian = next();
    out << "IFCSIUNIT(*,.PLANEANGLEUNIT.,$,.RADIAN.);\n";
    const int units = next();
    out << "IFCUNITASSIGNMENT((#" << metre << ",#" << radian << "));\n";
    const int project = next();
    out << "IFCPROJECT(" << guid(1) << owner << ",'model',$,$,$,$,(#" << context << "),#" << units << ");\n";
    const int placement = next();
    out << "IFCLOCALPLACEMENT($,#" << axes << ");\n";
    const int building = next();
    out << "IFCBUILDING(" << guid(2) << owner << ",'building',$,$,#" << placement << ",$,$,.ELEMENT.,$,$,$);\n";
    next();
    out << "IFCRELAGGREGATES(" << guid(3) << owner << ",$,$,#" << project << ",(#" << building << "));\n";

    std::string elements;
    for (size_t m = 0; m < model.parts.size(); ++m) {
        const ExportPart& p = model.parts[m];
        std::vector<int> points;
        for (const ExportVec& v : p.positions) points.push_back(point(toZUp(v)));
        std::string faces;
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            const int loop = next();
            out << "IFCPOLYLOOP((#" << points[p.indices[i]] << ",#" << points[p.indices[i + 1]] << ",#"
                << points[p.indices[i + 2]] << "));\n";
            const int bound = next();
            out << "IFCFACEOUTERBOUND(#" << loop << ",.T.);\n";
            const int face = next();
            out << "IFCFACE((#" << bound << "));\n";
            faces += (faces.empty() ? "#" : ",#") + std::to_string(face);
        }
        const int shell = next();
        out << "IFCCONNECTEDFACESET((" << faces << "));\n";
        const int surface = next();
        out << "IFCFACEBASEDSURFACEMODEL((#" << shell << "));\n";
        const int colour = next();
        out << "IFCCOLOURRGB($," << p.r << ',' << p.g << ',' << p.b << ");\n";
        const int shading = next();
        out << "IFCSURFACESTYLESHADING(#" << colour << ");\n";
        const int style = next();
        out << "IFCSURFACESTYLE('mat" << m << "',.BOTH.,(#" << shading << "));\n";
        const int assignment = next();
        out << "IFCPRESENTATIONSTYLEASSIGNMENT((#" << style << "));\n";
        next();
        out << "IFCSTYLEDITEM(#" << surface << ",(#" << assignment << "),$);\n";
        const int representation = next();
        out << "IFCSHAPEREPRESENTATION(#" << context << ",'Body','SurfaceModel',(#" << surface << "));\n";
        const int shape = next();
        out << "IFCPRODUCTDEFINITIONSHAPE($,$,(#" << representation << "));\n";
        const int element = next();
        out << "IFCBUILDINGELEMENTPROXY(" << guid(10 + m) << owner << ",'part" << m << "',$,$,#" << placement << ",#" << shape
            << ",$,$);\n";
        elements += (elements.empty() ? "#" : ",#") + std::to_string(element);
    }
    next();
    out << "IFCRELCONTAINEDINSPATIALSTRUCTURE(" << guid(4) << owner << ",$,$,(" << elements << "),#" << building << ");\n";
    out << "ENDSEC;\nEND-ISO-10303-21;\n";
    return saveBytes(file, out.str(), err);
}

} // namespace pv::convert_detail
