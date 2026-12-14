#include "Editor/Core/EditorTheme.h"

#include <filesystem>
#include <imgui.h>

namespace Rvelent::EditorTheme {

    const Palette& GetPalette() {
        static const Palette kPalette;
        return kPalette;
    }

    void SetupFontsAndStyle(float dpiScale) {
        ImGuiIO& io = ImGui::GetIO();

#if defined(_WIN32)
        constexpr const char* kFontPath = "C:/Windows/Fonts/verdana.ttf";
        if (std::filesystem::exists(kFontPath)) {
            ImFontConfig fontCfg;
            fontCfg.OversampleH = 4;
            fontCfg.OversampleV = 4;
            fontCfg.PixelSnapH = false;
            fontCfg.RasterizerMultiply = 1.1f;
            io.Fonts->AddFontFromFileTTF(kFontPath, 16.5f * dpiScale, &fontCfg);
            io.FontGlobalScale = 1.0f / dpiScale;
        }
#endif

        const Palette& pal = GetPalette();

        ImGuiStyle& style = ImGui::GetStyle();
        style.WindowRounding = 0.0f;
        style.ChildRounding = 3.0f;
        style.FrameRounding = 3.0f;
        style.GrabRounding = 2.0f;
        style.PopupRounding = 4.0f;
        style.TabRounding = 3.0f;
        style.WindowBorderSize = 1.0f;
        style.FrameBorderSize = 1.0f;
        style.TabBarBorderSize = 1.0f;
        style.DockingNodeHasCloseButton = false;
        style.WindowPadding = ImVec2(8.0f, 8.0f);
        style.FramePadding = ImVec2(6.0f, 4.0f);
        style.ItemSpacing = ImVec2(6.0f, 5.0f);
        style.IndentSpacing = 12.0f; // Compact tree indent so Outliner & Content Browser keep horizontal space

        ImVec4* c = style.Colors;
        c[ImGuiCol_Text]                 = pal.textPrimary;
        c[ImGuiCol_TextDisabled]         = pal.textMuted;
        c[ImGuiCol_WindowBg]             = pal.windowBg;
        c[ImGuiCol_ChildBg]              = pal.subPanelBg;
        c[ImGuiCol_PopupBg]              = ImVec4(0.130f, 0.134f, 0.146f, 0.98f);
        c[ImGuiCol_Border]               = pal.border;
        c[ImGuiCol_FrameBg]              = pal.inputBg;
        c[ImGuiCol_FrameBgHovered]       = ImVec4(0.165f, 0.172f, 0.188f, 1.00f);
        c[ImGuiCol_FrameBgActive]        = ImVec4(0.200f, 0.210f, 0.232f, 1.00f);
        c[ImGuiCol_TitleBg]              = ImVec4(0.085f, 0.088f, 0.095f, 1.00f);
        c[ImGuiCol_TitleBgActive]        = ImVec4(0.135f, 0.138f, 0.150f, 1.00f);
        c[ImGuiCol_TitleBgCollapsed]     = ImVec4(0.085f, 0.088f, 0.095f, 0.85f);
        c[ImGuiCol_MenuBarBg]            = ImVec4(0.088f, 0.090f, 0.100f, 1.00f);
        c[ImGuiCol_ScrollbarBg]          = ImVec4(0.085f, 0.088f, 0.095f, 1.00f);
        c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.270f, 0.280f, 0.310f, 1.00f);
        c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.370f, 0.380f, 0.420f, 1.00f);
        c[ImGuiCol_CheckMark]            = pal.accentHover;
        c[ImGuiCol_SliderGrab]           = ImVec4(0.320f, 0.340f, 0.380f, 1.00f);
        c[ImGuiCol_SliderGrabActive]     = pal.accentPrimary;
        c[ImGuiCol_Button]               = ImVec4(0.175f, 0.182f, 0.202f, 1.00f);
        c[ImGuiCol_ButtonHovered]        = ImVec4(0.235f, 0.248f, 0.278f, 1.00f);
        c[ImGuiCol_ButtonActive]         = pal.accentPrimary;
        c[ImGuiCol_Header]               = pal.selectionFill;
        c[ImGuiCol_HeaderHovered]        = ImVec4(0.215f, 0.225f, 0.252f, 1.00f);
        c[ImGuiCol_HeaderActive]         = ImVec4(pal.accentPrimary.x, pal.accentPrimary.y, pal.accentPrimary.z, 0.72f);
        c[ImGuiCol_Separator]            = pal.border;
        c[ImGuiCol_Tab]                  = ImVec4(0.095f, 0.098f, 0.108f, 1.00f);
        c[ImGuiCol_TabHovered]           = ImVec4(0.195f, 0.205f, 0.228f, 1.00f);
        c[ImGuiCol_TabSelected]          = ImVec4(0.168f, 0.174f, 0.192f, 1.00f);
        c[ImGuiCol_TabSelectedOverline]  = pal.accentPrimary;
        c[ImGuiCol_TabDimmed]            = ImVec4(0.085f, 0.088f, 0.095f, 1.00f);
        c[ImGuiCol_TabDimmedSelected]    = ImVec4(0.140f, 0.145f, 0.160f, 1.00f);
        c[ImGuiCol_DockingPreview]       = ImVec4(pal.accentPrimary.x, pal.accentPrimary.y, pal.accentPrimary.z, 0.55f);
        c[ImGuiCol_DockingEmptyBg]       = ImVec4(0.075f, 0.078f, 0.085f, 1.00f);
    }

}
