#pragma once

#include "ModelFormats.h"

#include <QStringList>

namespace pv::formats {

// "*.ext" for every format PrismView opens.
inline QStringList wildcards() {
    QStringList out;
    const auto add = [&out](const auto& list) {
        for (const char* ext : list) out << QStringLiteral("*.") + QLatin1String(ext);
    };
    add(kNative);
    add(kAssimp);
    add(kBlender);
    return out;
}

// Filters for the open-file dialogs.
inline QStringList nameFilters() {
    return {
        QStringLiteral("Supported 3D Models (%1)").arg(wildcards().join(QLatin1Char(' '))),
        QStringLiteral("glTF 2.0 (*.glb *.gltf)"),
        QStringLiteral("Autodesk FBX (*.fbx)"),
        QStringLiteral("Wavefront OBJ (*.obj)"),
        QStringLiteral("STL Mesh (*.stl)"),
        QStringLiteral("PLY Mesh (*.ply)"),
        QStringLiteral("Collada (*.dae)"),
        QStringLiteral("3D Studio (*.3ds *.ase)"),
        QStringLiteral("3D Printing (*.3mf *.amf *.stl)"),
        QStringLiteral("CAD (*.dxf *.ifc *.off)"),
        QStringLiteral("Game Models (*.md2 *.md3 *.md5mesh *.mdl *.ms3d *.smd *.iqm *.b3d)"),
        QStringLiteral("USD / Alembic, needs Blender (*.usd *.usda *.usdc *.usdz *.abc)"),
        QStringLiteral("Blender Scene, needs Blender (*.blend)"),
        QStringLiteral("All Files (*.*)"),
    };
}

} // namespace pv::formats
