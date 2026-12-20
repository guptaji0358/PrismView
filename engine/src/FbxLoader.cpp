#include "FbxLoader.h"

namespace pv {

bool FbxLoader::isAvailable() {
#if defined(PV_HAS_UFBX) && PV_HAS_UFBX
    return true;
#else
    return false;
#endif
}

std::string FbxLoader::unavailableReason() {
    return "FBX import requires vendored ufbx (third_party/ufbx.h and third_party/ufbx.c). "
           "Automatic download from raw.githubusercontent.com timed out in this offline environment.";
}

LoadResult FbxLoader::loadFromFile(const std::string& utf8Path) {
    (void)utf8Path;
#if defined(PV_HAS_UFBX) && PV_HAS_UFBX
    return {false, nullptr, "ufbx integration hook enabled, but FBX scene conversion is not yet implemented."};
#else
    return {false, nullptr, unavailableReason()};
#endif
}

} // namespace pv
