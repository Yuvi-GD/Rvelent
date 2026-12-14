#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

namespace Rvelent::EditorTheme {

    void SetupFontsAndStyle(float dpiScale);

    inline bool ContainsCaseInsensitive(std::string_view haystack, std::string_view needle) {
        if (needle.empty()) {
            return true;
        }
        auto lower = [](std::string_view s) {
            std::string out(s);
            std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            return out;
        };
        return lower(haystack).find(lower(needle)) != std::string::npos;
    }

}
