#include "GltfDraco.h"

#include "cgltf.h"
#include "draco/compression/decode.h"

#include <cstdint>
#include <cstring>

namespace pv {

DracoGeometry::DracoGeometry() = default;
DracoGeometry::~DracoGeometry() = default;

// Gives the accessor a tightly packed buffer of its own and returns it for filling.
unsigned char* DracoGeometry::addView(void* target, size_t count, size_t elementSize) {
    auto* accessor = static_cast<cgltf_accessor*>(target);
    std::vector<unsigned char>& bytes = bytes_.emplace_back(count * elementSize);
    cgltf_buffer_view& view = *views_.emplace_back(std::make_unique<cgltf_buffer_view>());
    view.data = bytes.data();
    view.size = bytes.size();
    accessor->buffer_view = &view;
    accessor->offset = 0;
    accessor->stride = elementSize;
    accessor->is_sparse = 0;
    return bytes.data();
}

namespace {

template <typename T>
bool copyValues(const draco::PointAttribute& attribute, size_t points, int components, unsigned char* out) {
    T value[16] = {};
    for (size_t i = 0; i < points; ++i) {
        const auto index = attribute.mapped_index(draco::PointIndex(static_cast<uint32_t>(i)));
        if (index.value() >= attribute.size() ||
            !attribute.ConvertValue<T>(index, static_cast<int8_t>(components), value)) {
            return false;
        }
        std::memcpy(out + i * components * sizeof(T), value, components * sizeof(T));
    }
    return true;
}

bool copyAttribute(const draco::PointAttribute& attribute, const cgltf_accessor& accessor, int components,
                   size_t points, unsigned char* out) {
    switch (accessor.component_type) {
    case cgltf_component_type_r_32f: return copyValues<float>(attribute, points, components, out);
    case cgltf_component_type_r_8: return copyValues<int8_t>(attribute, points, components, out);
    case cgltf_component_type_r_8u: return copyValues<uint8_t>(attribute, points, components, out);
    case cgltf_component_type_r_16: return copyValues<int16_t>(attribute, points, components, out);
    case cgltf_component_type_r_16u: return copyValues<uint16_t>(attribute, points, components, out);
    case cgltf_component_type_r_32u: return copyValues<uint32_t>(attribute, points, components, out);
    default: return false;
    }
}

bool copyIndices(const draco::Mesh& mesh, cgltf_component_type type, unsigned char* out) {
    size_t at = 0;
    for (uint32_t f = 0; f < mesh.num_faces(); ++f) {
        const draco::Mesh::Face& face = mesh.face(draco::FaceIndex(f));
        for (int c = 0; c < 3; ++c, ++at) {
            const uint32_t index = face[c].value();
            if (index >= mesh.num_points()) return false;
            if (type == cgltf_component_type_r_8u && index <= UINT8_MAX) {
                out[at] = static_cast<uint8_t>(index);
            } else if (type == cgltf_component_type_r_16u && index <= UINT16_MAX) {
                const uint16_t narrow = static_cast<uint16_t>(index);
                std::memcpy(out + at * 2, &narrow, 2);
            } else if (type == cgltf_component_type_r_32u) {
                std::memcpy(out + at * 4, &index, 4);
            } else {
                return false;
            }
        }
    }
    return true;
}

} // namespace

bool DracoGeometry::decode(cgltf_data* data, std::string& error) {
    error = "The Draco-compressed geometry in this model is corrupt.";
    for (cgltf_size m = 0; m < data->meshes_count; ++m) {
        for (cgltf_size p = 0; p < data->meshes[m].primitives_count; ++p) {
            cgltf_primitive& prim = data->meshes[m].primitives[p];
            if (!prim.has_draco_mesh_compression) continue;
            const cgltf_draco_mesh_compression& draco = prim.draco_mesh_compression;
            const cgltf_buffer_view* source = draco.buffer_view;
            if (!source || !source->buffer || !source->buffer->data || !prim.indices) return false;

            draco::DecoderBuffer buffer;
            buffer.Init(static_cast<const char*>(source->buffer->data) + source->offset, source->size);
            draco::Decoder decoder;
            auto decoded = decoder.DecodeMeshFromBuffer(&buffer);
            if (!decoded.ok()) return false;
            const std::unique_ptr<draco::Mesh> mesh = std::move(decoded).value();
            if (prim.indices->count != static_cast<cgltf_size>(mesh->num_faces()) * 3) return false;

            const size_t points = mesh->num_points();
            for (cgltf_size a = 0; a < draco.attributes_count; ++a) {
                // cgltf reads the Draco attribute id as an accessor index: turn it back into the id.
                const uint32_t id = static_cast<uint32_t>(draco.attributes[a].data - data->accessors);
                const draco::PointAttribute* attribute = mesh->GetAttributeByUniqueId(id);
                if (!attribute) return false;
                cgltf_accessor* accessor = nullptr;
                for (cgltf_size i = 0; i < prim.attributes_count; ++i) {
                    if (std::strcmp(prim.attributes[i].name, draco.attributes[a].name) == 0) {
                        accessor = prim.attributes[i].data;
                    }
                }
                if (!accessor || accessor->count != points) return false;
                const int components = static_cast<int>(cgltf_num_components(accessor->type));
                const size_t size = cgltf_calc_size(accessor->type, accessor->component_type);
                if (components < 1 || components > 4) return false;
                unsigned char* out = addView(accessor, points, size);
                if (!copyAttribute(*attribute, *accessor, components, points, out)) return false;
            }

            const cgltf_component_type type = prim.indices->component_type;
            unsigned char* out = addView(prim.indices, prim.indices->count, cgltf_component_size(type));
            if (!copyIndices(*mesh, type, out)) return false;
        }
    }
    error.clear();
    return true;
}

} // namespace pv
