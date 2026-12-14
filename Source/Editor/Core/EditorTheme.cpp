#include "Editor/Core/EditorTheme.h"

#include <filesystem>
#include <imgui.h>

namespace Rvelent::EditorTheme {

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
        style.DockingNodeHasCloseButton = false; // Keep only the per-tab close button next to the title
        style.WindowPadding = ImVec2(8.0f, 8.0f);
        style.FramePadding = ImVec2(6.0f, 4.0f);
        style.ItemSpacing = ImVec2(6.0f, 5.0f);

        const ImVec4 accent      = ImVec4(0.12f, 0.56f, 0.98f, 1.00f);
        const ImVec4 accentHover = ImVec4(0.24f, 0.64f, 1.00f, 1.00f);

        ImVec4* c = style.Colors;
        c[ImGuiCol_Text]                 = ImVec4(0.90f, 0.91f, 0.93f, 1.00f);
        c[ImGuiCol_TextDisabled]         = ImVec4(0.50f, 0.52f, 0.56f, 1.00f);
        c[ImGuiCol_WindowBg]             = ImVec4(0.115f, 0.118f, 0.128f, 1.00f);
        c[ImGuiCol_ChildBg]              = ImVec4(0.098f, 0.100f, 0.110f, 1.00f);
        c[ImGuiCol_PopupBg]              = ImVec4(0.135f, 0.138f, 0.150f, 0.98f);
        c[ImGuiCol_Border]               = ImVec4(0.20f, 0.21f, 0.23f, 1.00f);
        c[ImGuiCol_FrameBg]              = ImVec4(0.075f, 0.078f, 0.085f, 1.00f);
        c[ImGuiCol_FrameBgHovered]       = ImVec4(0.17f, 0.175f, 0.195f, 1.00f);
        c[ImGuiCol_FrameBgActive]        = ImVec4(0.21f, 0.22f, 0.25f, 1.00f);
        c[ImGuiCol_TitleBg]              = ImVec4(0.085f, 0.088f, 0.095f, 1.00f);
        c[ImGuiCol_TitleBgActive]        = ImVec4(0.135f, 0.138f, 0.150f, 1.00f);
        c[ImGuiCol_TitleBgCollapsed]     = ImVec4(0.085f, 0.088f, 0.095f, 0.85f);
        c[ImGuiCol_MenuBarBg]            = ImVec4(0.09f, 0.092f, 0.102f, 1.00f);
        c[ImGuiCol_ScrollbarBg]          = ImVec4(0.085f, 0.088f, 0.095f, 1.00f);
        c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.27f, 0.28f, 0.31f, 1.00f);
        c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.37f, 0.38f, 0.42f, 1.00f);
        c[ImGuiCol_CheckMark]            = accentHover;
        c[ImGuiCol_SliderGrab]           = ImVec4(0.32f, 0.34f, 0.38f, 1.00f);
        c[ImGuiCol_SliderGrabActive]     = accent;
        c[ImGuiCol_Button]               = ImVec4(0.18f, 0.19f, 0.215f, 1.00f);
        c[ImGuiCol_ButtonHovered]        = ImVec4(0.25f, 0.27f, 0.31f, 1.00f);
        c[ImGuiCol_ButtonActive]         = accent;
        c[ImGuiCol_Header]               = ImVec4(accent.x, accent.y, accent.z, 0.42f);
        c[ImGuiCol_HeaderHovered]        = ImVec4(0.22f, 0.23f, 0.26f, 1.00f);
        c[ImGuiCol_HeaderActive]         = ImVec4(accent.x, accent.y, accent.z, 0.70f);
        c[ImGuiCol_Separator]            = ImVec4(0.20f, 0.21f, 0.23f, 1.00f);
        c[ImGuiCol_Tab]                  = ImVec4(0.095f, 0.098f, 0.108f, 1.00f);
        c[ImGuiCol_TabHovered]           = ImVec4(0.20f, 0.21f, 0.24f, 1.00f);
        c[ImGuiCol_TabSelected]          = ImVec4(0.175f, 0.180f, 0.198f, 1.00f);
        c[ImGuiCol_TabSelectedOverline]  = accent;
        c[ImGuiCol_TabDimmed]            = ImVec4(0.085f, 0.088f, 0.095f, 1.00f);
        c[ImGuiCol_TabDimmedSelected]    = ImVec4(0.14f, 0.145f, 0.16f, 1.00f);
        c[ImGuiCol_DockingPreview]       = ImVec4(accent.x, accent.y, accent.z, 0.55f);
        c[ImGuiCol_DockingEmptyBg]       = ImVec4(0.075f, 0.078f, 0.085f, 1.00f);
    }

}
