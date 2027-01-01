#pragma once

#include <QString>

#include <functional>
#include <string>

namespace pv {

// Runs headless Blender (10 minute limit) to turn the input into `outName`, whose extension
// picks the format: glb, fbx, usd, usda, usdc, usdz, abc or blend. The result and any files
// beside it are in the folder of outFile. outTempDir is filled even on failure; the caller removes it.
bool convertWithBlender(const std::string& inputPath, const std::string& blenderExe, const QString& outName,
                        const std::function<bool()>& cancelled, QString& outFile, QString& outTempDir,
                        std::string& err);

// Turns a .blend, USD or Alembic file into a GLB with headless Blender (10 minute limit).
// outTempDir is filled even on failure; the caller removes it.
bool exportToGlbWithBlender(const std::string& inputPath, const std::string& blenderExe,
                            const std::function<bool()>& cancelled, QString& outGlb, QString& outTempDir,
                            std::string& err);

} // namespace pv
