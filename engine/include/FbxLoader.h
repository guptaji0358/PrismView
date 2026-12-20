#pragma once

#include "ModelLoader.h"

#include <string>

namespace pv {

// Clean loader interface for Autodesk FBX (.fbx) via ufbx (single-header MIT).
// Until third_party/ufbx.h and third_party/ufbx.c are vendored locally,
// isAvailable() returns false and pv_core keeps reporting PV_STATUS_PLANNED_FORMAT.
class FbxLoader {
public:
    static bool isAvailable();
    static std::string unavailableReason();
    static LoadResult loadFromFile(const std::string& utf8Path);
};

} // namespace pv
