#include "ExportBytes.h"

#include <vector>

// HMP and Terragen files hold a height map: one height per grid point, nothing underneath.
namespace pv::convert_detail {
namespace {

constexpr int kSide = 257;

struct Grid {
    std::vector<float> height = std::vector<float>(kSide * kSide, -1e30f);
    float minX = 1e30f, minY = 1e30f, cell = 1.0f, low = 1e30f, high = -1e30f;
};

// Looks down the model's up axis and keeps the highest surface at every grid point.
Grid sample(const ExportModel& model) {
    const ExportPart p = mergeParts(model);
    std::vector<ExportVec> points;
    for (const ExportVec& v : p.positions) points.push_back(toZUp(v));

    Grid grid;
    float maxX = -1e30f, maxY = -1e30f;
    for (const ExportVec& v : points) {
        grid.minX = std::min(grid.minX, v.x);
        grid.minY = std::min(grid.minY, v.y);
        maxX = std::max(maxX, v.x);
        maxY = std::max(maxY, v.y);
        grid.low = std::min(grid.low, v.z);
        grid.high = std::max(grid.high, v.z);
    }
    grid.cell = std::max({maxX - grid.minX, maxY - grid.minY, 1e-6f}) / (kSide - 1);

    for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
        const ExportVec &a = points[p.indices[i]], &b = points[p.indices[i + 1]], &c = points[p.indices[i + 2]];
        const float area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
        if (std::fabs(area) < 1e-12f) continue; // seen edge-on
        const auto column = [&](float x) { return (x - grid.minX) / grid.cell; };
        const auto row = [&](float y) { return (y - grid.minY) / grid.cell; };
        const int x0 = std::max(0, static_cast<int>(std::floor(column(std::min({a.x, b.x, c.x})))));
        const int x1 = std::min(kSide - 1, static_cast<int>(std::ceil(column(std::max({a.x, b.x, c.x})))));
        const int y0 = std::max(0, static_cast<int>(std::floor(row(std::min({a.y, b.y, c.y})))));
        const int y1 = std::min(kSide - 1, static_cast<int>(std::ceil(row(std::max({a.y, b.y, c.y})))));
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const float px = grid.minX + x * grid.cell, py = grid.minY + y * grid.cell;
                const float u = ((px - a.x) * (c.y - a.y) - (c.x - a.x) * (py - a.y)) / area;
                const float v = ((b.x - a.x) * (py - a.y) - (px - a.x) * (b.y - a.y)) / area;
                if (u < -1e-4f || v < -1e-4f || u + v > 1.0001f) continue;
                float& h = grid.height[y * kSide + x];
                h = std::max(h, a.z + u * (b.z - a.z) + v * (c.z - a.z));
            }
        }
    }
    for (float& h : grid.height) {
        if (h < -1e29f) h = grid.low; // nothing there: ground level
    }
    return grid;
}

bool ter(const std::filesystem::path& file, const ExportModel& model, std::string& err) {
    const Grid grid = sample(model);
    // Terragen multiplies every value, horizontal and vertical, by the scale.
    const float mid = (grid.high + grid.low) * 0.5f / grid.cell;
    const float span = std::max((grid.high - grid.low) / grid.cell, 1.0f);
    const int base = static_cast<int>(std::lround(std::fmin(std::fmax(mid, -32000.0f), 32000.0f)));
    const int scale = static_cast<int>(std::fmin(std::ceil(span * 65536.0f / 60000.0f) + 1.0f, 32000.0f));

    Bytes out;
    out.data = "TERRAGENTERRAIN SIZE";
    out.u16(kSide - 1);
    out.u16(0);
    out.data += "XPTS";
    out.u16(kSide);
    out.u16(0);
    out.data += "YPTS";
    out.u16(kSide);
    out.u16(0);
    out.data += "SCAL";
    for (int i = 0; i < 3; ++i) out.f32(grid.cell);
    out.data += "ALTW";
    out.put(static_cast<int16_t>(scale));
    out.put(static_cast<int16_t>(base));
    for (const float h : grid.height) {
        const float stored = (h / grid.cell - base) * 65536.0f / scale;
        out.put(static_cast<int16_t>(std::lround(std::fmin(std::fmax(stored, -32768.0f), 32767.0f))));
    }
    out.data += "EOF ";
    return saveBytes(file, out.data, err);
}

bool hmp(const std::filesystem::path& file, const ExportModel& model, std::string& err) {
    const Grid grid = sample(model);
    // A reader computes height = (value / 65535 - 0.5) * spacing * 8, so the format only holds
    // heights within four grid cells. Taller models are flattened to fit.
    const float unit = grid.cell * 8.0f;
    const float reach = std::max({std::fabs(grid.low), std::fabs(grid.high)});
    const float squash = reach > unit * 0.5f ? unit * 0.5f / reach : 1.0f;

    Bytes out;
    out.data = "HMP7";
    out.u32(7);
    for (int i = 0; i < 7; ++i) out.f32(i < 3 ? 1.0f : 0.0f);
    out.f32(grid.cell);
    out.f32(grid.cell);
    out.f32(static_cast<float>(kSide));
    for (const size_t v : {size_t(0), size_t(0), size_t(0), size_t(kSide * kSide), size_t(0), size_t(1), size_t(0),
                           size_t(0)}) {
        out.u32(v);
    }
    out.f32(0.0f);
    out.data.resize(120, '\0');
    for (const float h : grid.height) {
        out.u16(static_cast<size_t>(std::lround((h * squash / unit + 0.5f) * 65535.0f)));
        out.u8(0);
        out.u8(0);
    }
    return saveBytes(file, out.data, err);
}

} // namespace

bool writeTerrainExtra(const std::string& ext, const std::filesystem::path& file, const ExportModel& model,
                       std::string& err) {
    if (ext == ".ter") return ter(file, model, err);
    if (ext == ".hmp") return hmp(file, model, err);
    err = "Unsupported output format: " + ext;
    return false;
}

} // namespace pv::convert_detail
