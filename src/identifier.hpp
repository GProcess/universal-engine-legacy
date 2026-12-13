#pragma once

#include <string_view>

namespace universal::identifier {
inline bool valid(std::string_view id, bool single = false) {
    if (id.empty() || id.size() > (single ? 63u : 255u))
        return false;
    unsigned segments = 1, length = 0;
    bool underscore = false;
    for (char ch : id) {
        if (ch == '.') {
            if (single || !length || underscore || ++segments > 16)
                return false;
            length = 0;
            continue;
        }
        const bool letter = 'a' <= ch && ch <= 'z';
        if (!letter && (!length || (!(ch >= '0' && ch <= '9') && (ch != '_' || underscore))))
            return false;
        underscore = ch == '_';
        if (++length > 63)
            return false;
    }
    return length && !underscore;
}

} // namespace universal::identifier
