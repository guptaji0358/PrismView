// PrismView addition: a locale whose numbers are formatted with std::to_chars. The text is the
// same as the classic "C" locale gives, several times faster for large meshes.
#pragma once

#include <charconv>
#include <locale>

namespace Assimp {

class PvFastNumPut : public std::num_put<char> {
protected:
    iter_type do_put(iter_type out, std::ios_base &s, char fill, double v) const override {
        const auto special = std::ios_base::floatfield | std::ios_base::showpoint | std::ios_base::showpos |
                             std::ios_base::uppercase;
        if ((s.flags() & special) || s.width() != 0 || s.precision() < 1 || s.precision() > 17) {
            return std::num_put<char>::do_put(out, s, fill, v);
        }
        char buffer[48];
        const auto r = std::to_chars(buffer, buffer + sizeof(buffer), v, std::chars_format::general,
                                     static_cast<int>(s.precision()));
        for (const char *c = buffer; c != r.ptr; ++c) *out++ = *c;
        return out;
    }
};

inline std::locale pvFastLocale() {
    return std::locale(std::locale::classic(), new PvFastNumPut); // the locale owns the facet
}

} // namespace Assimp
