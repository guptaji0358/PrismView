#pragma once

#include <QString>
#include <QStringList>

#include <functional>
#include <string>

namespace pv {

// Runs headless Blender once (10 minute limit per output) to turn the input into every name in
// `outNames`; the extension picks the format: glb, fbx, usd, usda, usdc, usdz, abc or blend.
// Each result and its side files are in a folder of their own (outFiles). A format that fails
// leaves no file; the others are still written. outTempDir is filled even on failure.
bool convertWithBlender(const std::string& inputPath, const std::string& blenderExe, const QStringList& outNames,
                        const std::function<bool()>& cancelled, QStringList& outFiles, QString& outTempDir,
                        std::string& err);

// Turns a .blend, USD or Alembic file into a GLB with headless Blender (10 minute limit).
// outTempDir is filled even on failure; the caller removes it.
bool exportToGlbWithBlender(const std::string& inputPath, const std::string& blenderExe,
                            const std::function<bool()>& cancelled, QString& outGlb, QString& outTempDir,
                            std::string& err);

} // namespace pv
