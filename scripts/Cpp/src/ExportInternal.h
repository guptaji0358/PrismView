#pragma once

#include "ExportModel.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <fstream>
#include <ios>
#include <string>
#include <string_view>
#include <type_traits>

namespace pv::convert_detail {

// Text output that never uses the user's decimal separator. Numbers are written like "%.9g";
// std::to_chars is several times faster than a string stream.
class TextStream {
public:
    TextStream& operator<<(std::string_view text) { out_ += text; return *this; }
    TextStream& operator<<(char c) { out_ += c; return *this; }
    // std::hex, std::dec and std::showpoint.
    TextStream& operator<<(std::ios_base& (*flag)(std::ios_base&)) {
        if (flag == std::hex) base_ = 16;
        else if (flag == std::dec) base_ = 10;
        else if (flag == std::showpoint) showPoint_ = true;
        return *this;
    }
    template <class T, std::enable_if_t<std::is_arithmetic_v<T>, int> = 0>
    TextStream& operator<<(T value) {
        char buffer[32];
        std::to_chars_result end;
        if constexpr (std::is_floating_point_v<T>) {
            end = std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::general, 9);
            const std::string_view number(buffer, static_cast<size_t>(end.ptr - buffer));
            if (showPoint_ && number.find('.') == std::string_view::npos) {
                const size_t at = std::min(number.find('e'), number.size()); // "1." and "1.e+10"
                out_.append(number.substr(0, at)).append(1, '.').append(number.substr(at));
                return *this;
            }
        } else if constexpr (sizeof(T) == 1) {
            return *this << static_cast<char>(value); // as a stream does
        } else {
            end = std::to_chars(buffer, buffer + sizeof(buffer), value, base_);
        }
        out_.append(buffer, end.ptr);
        return *this;
    }
    const std::string& str() const { return out_; }

private:
    std::string out_;
    int base_ = 10;
    bool showPoint_ = false;
};

inline TextStream textStream() { return {}; }

inline bool saveBytes(const std::filesystem::path& file, const std::string& bytes, std::string& err) {
    std::ofstream out(file, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    out.close();
    if (!out) err = "Could not write " + file.u8string();
    return static_cast<bool>(out);
}

// Axis changes. Each is a rotation, so triangle winding is unchanged.
inline ExportVec toZUp(const ExportVec& v) { return {v.x, -v.z, v.y}; }
inline ExportVec mirrorZ(const ExportVec& v) { return {v.x, v.y, -v.z}; } // a mirror: flip winding too

bool writeTextExtra(const std::string& ext, const std::filesystem::path& file, const ExportModel& model,
                    std::string& err);

bool writeSceneExtra(const std::string& ext, const std::filesystem::path& file, const ExportModel& model,
                     std::string& err);

} // namespace pv::convert_detail
