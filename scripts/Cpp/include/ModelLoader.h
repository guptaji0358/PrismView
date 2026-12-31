#pragma once

#include "SceneData.h"

#include <memory>
#include <string>
#include <vector>

namespace pv {

struct LoadResult {
    bool ok = false;
    std::unique_ptr<SceneModel> model;
    std::string error;
};

struct EnvironmentMap {
    std::string filePath;
    std::string fileName;
    int width = 0;
    int height = 0;
    std::vector<float> rgbaPixels; // Linear float RGBA (width * height * 4)
};

struct HdrLoadResult {
    bool ok = false;
    std::shared_ptr<EnvironmentMap> env;
    std::string error;
};

class ModelLoader {
public:
    static LoadResult loadFromFile(const std::string& utf8Path);
    static HdrLoadResult loadHdrEnvironment(const std::string& utf8Path);

    // Creates a lightweight procedural reference cube (used in unit tests or fallback demo).
    static std::unique_ptr<SceneModel> createProceduralTestCube();

private:
    static LoadResult loadUnguarded(const std::string& utf8Path);
};

} // namespace pv
