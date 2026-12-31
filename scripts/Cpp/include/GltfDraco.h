#pragma once

#include <deque>
#include <memory>
#include <string>
#include <vector>

struct cgltf_data;
struct cgltf_buffer_view;

namespace pv {

// Owns the decoded geometry that the accessors point at. Keep it alive while the accessors are read.
class DracoGeometry {
public:
    DracoGeometry();
    ~DracoGeometry();

    // Decodes every KHR_draco_mesh_compression primitive and points its accessors at the result,
    // so they read like uncompressed ones. False, with `error` set, when the data is bad.
    bool decode(cgltf_data* data, std::string& error);

private:
    unsigned char* addView(void* accessor, size_t count, size_t elementSize);

    std::deque<std::vector<unsigned char>> bytes_;
    std::deque<std::unique_ptr<cgltf_buffer_view>> views_;
};

} // namespace pv
