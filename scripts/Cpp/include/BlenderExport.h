#pragma once

#include <QString>

#include <functional>
#include <string>

namespace pv {

// Turns a .blend, USD or Alembic file into a GLB with headless Blender (10 minute limit).
// outTempDir is filled even on failure; the caller removes it.
bool exportToGlbWithBlender(const std::string& inputPath, const std::string& blenderExe,
                            const std::function<bool()>& cancelled, QString& outGlb, QString& outTempDir,
                            std::string& err);

} // namespace pv
