#pragma once

#include "SceneData.h"

#include <memory>
#include <string>

namespace pv {

struct LoadResult {
    bool ok = false;
    std::unique_ptr<SceneModel> model;
    std::string error;
};

class ModelLoader {
public:
    static LoadResult loadFromFile(const std::string& utf8Path);

    // Creates a lightweight procedural reference cube (used in unit tests or fallback demo).
    static std::unique_ptr<SceneModel> createProceduralTestCube();
};

} // namespace pv
