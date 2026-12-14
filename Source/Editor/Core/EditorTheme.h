#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <imgui.h>

namespace Rvelent::EditorTheme {

    struct Palette {
        ImVec4 windowBg           {0.115f, 0.118f, 0.125f, 1.00f};
        ImVec4 panelBg            {0.130f, 0.134f, 0.145f, 1.00f};
        ImVec4 subPanelBg         {0.094f, 0.098f, 0.106f, 1.00f};
        ImVec4 inputBg            {0.072f, 0.075f, 0.082f, 1.00f};

        ImVec4 sectionHeader      {0.178f, 0.184f, 0.200f, 1.00f};
        ImVec4 sectionHeaderHover {0.228f, 0.236f, 0.256f, 1.00f};
        ImVec4 sectionHeaderActive{0.265f, 0.275f, 0.300f, 1.00f};

        ImVec4 cardBg             {0.116f, 0.120f, 0.132f, 1.00f};
        ImVec4 cardHover          {0.168f, 0.175f, 0.192f, 1.00f};
        ImVec4 cardSelectedBg     {0.142f, 0.245f, 0.388f, 1.00f};
        ImVec4 cardBorder         {0.220f, 0.228f, 0.245f, 1.00f};

        ImVec4 accentPrimary      {0.140f, 0.505f, 0.900f, 1.00f};
        ImVec4 accentHover        {0.225f, 0.590f, 0.975f, 1.00f};
        ImVec4 selectionFill      {0.140f, 0.390f, 0.700f, 0.48f};
        ImVec4 selectionBorder    {0.215f, 0.575f, 0.960f, 1.00f};

        ImVec4 greenAddBg         {0.110f, 0.450f, 0.245f, 1.00f};
        ImVec4 greenAddHover      {0.155f, 0.565f, 0.320f, 1.00f};
        ImVec4 greenAddActive     {0.085f, 0.375f, 0.200f, 1.00f};

        ImVec4 dangerBg           {0.340f, 0.140f, 0.140f, 0.85f};
        ImVec4 dangerHover        {0.620f, 0.220f, 0.220f, 1.00f};
        ImVec4 warningBg          {0.300f, 0.210f, 0.080f, 0.92f};
        ImVec4 warningText        {0.980f, 0.820f, 0.350f, 1.00f};
        ImVec4 successBadge       {0.280f, 0.780f, 0.460f, 1.00f};

        ImVec4 textPrimary        {0.900f, 0.910f, 0.930f, 1.00f};
        ImVec4 textMuted          {0.520f, 0.540f, 0.590f, 1.00f};
        ImVec4 border             {0.205f, 0.212f, 0.230f, 1.00f};

        ImVec4 axisX              {0.720f, 0.180f, 0.180f, 1.00f};
        ImVec4 axisXHover         {0.850f, 0.250f, 0.250f, 1.00f};
        ImVec4 axisY              {0.180f, 0.600f, 0.220f, 1.00f};
        ImVec4 axisYHover         {0.250f, 0.720f, 0.300f, 1.00f};
        ImVec4 axisZ              {0.160f, 0.440f, 0.800f, 1.00f};
        ImVec4 axisZHover         {0.240f, 0.560f, 0.940f, 1.00f};
    };

    const Palette& GetPalette();
    void SetupFontsAndStyle(float dpiScale);

    inline ImU32 ToCol32(const ImVec4& v) {
        return ImGui::ColorConvertFloat4ToU32(v);
    }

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
