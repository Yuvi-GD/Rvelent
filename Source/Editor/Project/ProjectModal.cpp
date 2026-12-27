#include "Editor/Project/ProjectModal.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>
#include <imgui.h>

#include "Editor/Core/Window.h"
#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Editor/Components/PropertyGrid.h"
#include "Editor/Core/EditorWidgets.h"
#include "Editor/Project/ProjectManager.h"
#include "Core/Diagnostics/Log.h"
#include "Core/IO/VFS.h"
#include "Core/KernelHost/RvelentEngine.h"

namespace Rvelent {

    namespace {
        constexpr float kFooterHeight = 56.0f;
        constexpr float kHeaderHeight = 76.0f;
        constexpr float kCreateBarHeight = 148.0f;

        struct Gradient {
            ImVec4 top;
            ImVec4 bottom;
        };

        struct BrowserCard {
            std::string name;
            std::string description;
            std::string location;
            std::string footerRight;
            bool missing = false;
        };

        struct CardInteraction {
            bool clicked = false;
            bool activated = false;
            bool rightClicked = false;
        };

        ImVec4 WithAlpha(ImVec4 color, float alpha) {
            color.w = alpha;
            return color;
        }

        Gradient PickGradient(std::string_view key, bool muted = false) {
            static const Gradient kPalette[] = {
                {ImVec4(0.09f, 0.30f, 0.56f, 1.0f), ImVec4(0.15f, 0.52f, 0.86f, 1.0f)},
                {ImVec4(0.07f, 0.33f, 0.36f, 1.0f), ImVec4(0.12f, 0.58f, 0.57f, 1.0f)},
                {ImVec4(0.26f, 0.20f, 0.52f, 1.0f), ImVec4(0.46f, 0.35f, 0.86f, 1.0f)},
                {ImVec4(0.42f, 0.26f, 0.10f, 1.0f), ImVec4(0.78f, 0.47f, 0.15f, 1.0f)},
                {ImVec4(0.40f, 0.15f, 0.26f, 1.0f), ImVec4(0.72f, 0.28f, 0.44f, 1.0f)},
                {ImVec4(0.16f, 0.23f, 0.31f, 1.0f), ImVec4(0.29f, 0.41f, 0.54f, 1.0f)},
            };
            if (muted) {
                return Gradient{ImVec4(0.15f, 0.16f, 0.18f, 1.0f), ImVec4(0.24f, 0.25f, 0.28f, 1.0f)};
            }
            uint32_t hash = 2166136261u;
            for (unsigned char c : key) {
                hash ^= c;
                hash *= 16777619u;
            }
            return kPalette[hash % (sizeof(kPalette) / sizeof(kPalette[0]))];
        }

        std::string Monogram(const std::string& name) {
            std::string out;
            for (unsigned char c : name) {
                if (std::isalnum(c)) {
                    out.push_back(static_cast<char>(std::toupper(c)));
                    if (out.size() == 2) {
                        break;
                    }
                }
            }
            return out.empty() ? std::string("RV") : out;
        }

        std::string TrimCopy(const std::string& text) {
            size_t start = 0;
            while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start]))) {
                ++start;
            }
            size_t end = text.size();
            while (end > start && std::isspace(static_cast<unsigned char>(text[end - 1]))) {
                --end;
            }
            return text.substr(start, end - start);
        }

        bool IsValidProjectName(const std::string& name) {
            if (name.empty() || name == "." || name == "..") {
                return false;
            }
            for (unsigned char c : name) {
                if (c < 32 || c == '<' || c == '>' || c == ':' || c == '"' || c == '/' || c == '\\' || c == '|' || c == '?' || c == '*') {
                    return false;
                }
            }
            return true;
        }

        std::string Ellipsize(const std::string& text, float maxWidth) {
            if (text.empty() || maxWidth <= 0.0f) {
                return {};
            }
            if (ImGui::CalcTextSize(text.c_str()).x <= maxWidth) {
                return text;
            }
            const char* ellipsis = "...";
            std::string out = text;
            while (!out.empty() && ImGui::CalcTextSize((out + ellipsis).c_str()).x > maxWidth) {
                out.pop_back();
            }
            return out + ellipsis;
        }

        std::string FormatRelativeTime(int64_t epochSec) {
            if (epochSec <= 0) {
                return {};
            }
            const int64_t now = static_cast<int64_t>(std::time(nullptr));
            const int64_t diff = std::max<int64_t>(0, now - epochSec);
            if (diff < 60) {
                return "Just now";
            }
            if (diff < 3600) {
                return std::to_string(diff / 60) + "m ago";
            }
            if (diff < 86400) {
                return std::to_string(diff / 3600) + "h ago";
            }
            if (diff < 86400 * 7) {
                return std::to_string(diff / 86400) + "d ago";
            }
            const std::time_t t = static_cast<std::time_t>(epochSec);
            std::tm tmv{};
#if defined(_WIN32)
            localtime_s(&tmv, &t);
#else
            localtime_r(&t, &tmv);
#endif
            char buf[32]{};
            std::strftime(buf, sizeof(buf), "%Y-%m-%d", &tmv);
            return buf;
        }

        void DrawPill(ImDrawList* dl, ImVec2 topRight, const char* text, const ImVec4& bg, const ImVec4& fg) {
            const ImVec2 ts = ImGui::CalcTextSize(text);
            const float padX = 8.0f;
            const float h = ts.y + 6.0f;
            const ImVec2 pMin(topRight.x - ts.x - padX * 2.0f, topRight.y);
            const ImVec2 pMax(topRight.x, pMin.y + h);
            dl->AddRectFilled(pMin, pMax, EditorTheme::ToCol32(bg), 4.0f);
            dl->AddText(ImVec2(pMin.x + padX, pMin.y + 3.0f), EditorTheme::ToCol32(fg), text);
        }

        void DrawMonogramBanner(ImDrawList* dl, ImVec2 pMin, ImVec2 pMax, const Gradient& g, const std::string& name, bool dimmed) {
            dl->AddRectFilledMultiColor(
                pMin, pMax,
                EditorTheme::ToCol32(g.top), EditorTheme::ToCol32(g.top),
                EditorTheme::ToCol32(g.bottom), EditorTheme::ToCol32(g.bottom));

            const float w = pMax.x - pMin.x;
            const float h = pMax.y - pMin.y;
            const ImU32 sheen = EditorTheme::ToCol32(ImVec4(1.0f, 1.0f, 1.0f, 0.055f));
            dl->AddQuadFilled(
                ImVec2(pMin.x + w * 0.64f, pMin.y), ImVec2(pMin.x + w * 0.82f, pMin.y),
                ImVec2(pMin.x + w * 0.56f, pMax.y), ImVec2(pMin.x + w * 0.38f, pMax.y), sheen);
            dl->AddCircleFilled(ImVec2(pMin.x + w - 14.0f, pMax.y + 4.0f), std::min(w, h) * 0.42f, sheen);

            const std::string mono = Monogram(name);
            const float monoSize = ImGui::GetFontSize() * 2.35f;
            const float approxW = static_cast<float>(mono.size()) * monoSize * 0.60f;
            dl->AddText(
                ImGui::GetFont(), monoSize,
                ImVec2(pMin.x + (w - approxW) * 0.5f, pMin.y + (h - monoSize) * 0.5f - 2.0f),
                EditorTheme::ToCol32(ImVec4(1.0f, 1.0f, 1.0f, dimmed ? 0.30f : 0.88f)),
                mono.c_str());
        }

        CardInteraction DrawProjectCard(ImGuiID id, const BrowserCard& item, const ImVec2& size, bool selected) {
            const auto& pal = EditorTheme::GetPalette();
            CardInteraction result;

            ImGui::PushID(static_cast<int>(id));
            const ImVec2 pos = ImGui::GetCursorScreenPos();
            ImGui::InvisibleButton("##ProjectCard", size);
            const ImVec2 pMin = pos;
            const ImVec2 pMax(pos.x + size.x, pos.y + size.y);
            const bool hovered = ImGui::IsItemHovered();
            if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
                result.clicked = true;
            }
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
                result.rightClicked = true;
            }
            if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                result.activated = true;
            }

            ImDrawList* dl = ImGui::GetWindowDrawList();
            const float rounding = 6.0f;
            const float thumbH = std::clamp(size.y * 0.50f, 108.0f, 128.0f);

            const ImVec4 bg = selected ? pal.cardSelectedBg : (hovered ? pal.cardHover : pal.cardBg);
            dl->AddRectFilled(pMin, pMax, EditorTheme::ToCol32(bg), rounding);

            const ImVec2 tMin(pMin.x + 1.0f, pMin.y + 1.0f);
            const ImVec2 tMax(pMax.x - 1.0f, pMin.y + thumbH);
            dl->PushClipRect(tMin, tMax, true);
            DrawMonogramBanner(dl, tMin, tMax, PickGradient(item.name, item.missing), item.name, item.missing);
            dl->PopClipRect();

            const float padX = 12.0f;
            const float textW = (pMax.x - pMin.x) - padX * 2.0f;
            const float bottomY = pMax.y - 24.0f;

            const std::string title = Ellipsize(item.name, textW);
            dl->AddText(ImVec2(pMin.x + padX, pMin.y + thumbH + 10.0f),
                        EditorTheme::ToCol32(item.missing ? pal.textMuted : pal.textPrimary), title.c_str());

            if (!item.description.empty()) {
                const ImVec2 descPos(pMin.x + padX, pMin.y + thumbH + 34.0f);
                dl->PushClipRect(descPos, ImVec2(pMax.x - padX, bottomY - 6.0f), true);
                dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), descPos,
                            EditorTheme::ToCol32(pal.textMuted),
                            item.description.c_str(), item.description.c_str() + item.description.size(), textW);
                dl->PopClipRect();
            }

            const float footerW = item.footerRight.empty() ? 0.0f : ImGui::CalcTextSize(item.footerRight.c_str()).x;
            const float locMaxW = textW - (footerW > 0.0f ? footerW + 10.0f : 0.0f);
            const std::string loc = Ellipsize(item.location, locMaxW);
            dl->AddText(ImVec2(pMin.x + padX, bottomY),
                        EditorTheme::ToCol32(WithAlpha(pal.textMuted, 0.85f)), loc.c_str());
            if (!item.footerRight.empty()) {
                dl->AddText(ImVec2(pMax.x - padX - footerW, bottomY),
                            EditorTheme::ToCol32(pal.textMuted), item.footerRight.c_str());
            }

            if (item.missing) {
                DrawPill(dl, ImVec2(tMax.x - 8.0f, tMin.y + 8.0f), "Missing",
                         ImVec4(0.55f, 0.19f, 0.12f, 0.92f), ImVec4(1.0f, 0.92f, 0.88f, 1.0f));
                dl->AddRectFilled(pMin, pMax, EditorTheme::ToCol32(ImVec4(0.03f, 0.03f, 0.04f, 0.24f)), rounding);
            }

            const ImVec4 borderColor = selected ? pal.selectionBorder : (hovered ? ImVec4(0.33f, 0.35f, 0.40f, 1.0f) : pal.cardBorder);
            dl->AddRect(pMin, pMax, EditorTheme::ToCol32(borderColor), rounding, 0, selected ? 2.0f : 1.0f);

            ImGui::PopID();
            return result;
        }

        CardInteraction DrawTemplateCard(ImGuiID id, const ProjectTemplateInfo& tpl, const ImVec2& size, bool selected) {
            const auto& pal = EditorTheme::GetPalette();
            CardInteraction result;

            ImGui::PushID(static_cast<int>(id));
            const ImVec2 pos = ImGui::GetCursorScreenPos();
            ImGui::InvisibleButton("##TemplateCard", size);
            const ImVec2 pMin = pos;
            const ImVec2 pMax(pos.x + size.x, pos.y + size.y);
            const bool hovered = ImGui::IsItemHovered();
            if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
                result.clicked = true;
            }

            ImDrawList* dl = ImGui::GetWindowDrawList();
            const float rounding = 6.0f;
            const float thumbH = std::clamp(size.y * 0.50f, 96.0f, 118.0f);

            const ImVec4 bg = selected ? pal.cardSelectedBg : (hovered ? pal.cardHover : pal.cardBg);
            dl->AddRectFilled(pMin, pMax, EditorTheme::ToCol32(bg), rounding);

            const ImVec2 tMin(pMin.x + 1.0f, pMin.y + 1.0f);
            const ImVec2 tMax(pMax.x - 1.0f, pMin.y + thumbH);
            dl->PushClipRect(tMin, tMax, true);
            DrawMonogramBanner(dl, tMin, tMax, PickGradient(tpl.name), tpl.name, false);
            dl->PopClipRect();

            DrawPill(dl, ImVec2(tMax.x - 8.0f, tMin.y + 8.0f), "TEMPLATE",
                     ImVec4(0.08f, 0.12f, 0.18f, 0.85f), ImVec4(0.84f, 0.90f, 1.0f, 1.0f));

            const float padX = 12.0f;
            const float textW = (pMax.x - pMin.x) - padX * 2.0f;
            const std::string title = Ellipsize(tpl.name, textW);
            dl->AddText(ImVec2(pMin.x + padX, pMin.y + thumbH + 10.0f),
                        EditorTheme::ToCol32(pal.textPrimary), title.c_str());
            const std::string desc = tpl.description.empty() ? "Starter project template." : tpl.description;
            const ImVec2 descPos(pMin.x + padX, pMin.y + thumbH + 34.0f);
            dl->PushClipRect(descPos, ImVec2(pMax.x - padX, pMax.y - 12.0f), true);
            dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), descPos,
                        EditorTheme::ToCol32(pal.textMuted),
                        desc.c_str(), desc.c_str() + desc.size(), textW);
            dl->PopClipRect();

            const ImVec4 borderColor = selected ? pal.selectionBorder : (hovered ? ImVec4(0.33f, 0.35f, 0.40f, 1.0f) : pal.cardBorder);
            dl->AddRect(pMin, pMax, EditorTheme::ToCol32(borderColor), rounding, 0, selected ? 2.0f : 1.0f);

            if (selected) {
                const ImVec2 c(pMax.x - 15.0f, pMax.y - 15.0f);
                dl->AddCircleFilled(c, 7.0f, EditorTheme::ToCol32(pal.accentPrimary));
                dl->AddLine(ImVec2(c.x - 3.5f, c.y), ImVec2(c.x - 0.8f, c.y + 2.8f), EditorTheme::ToCol32(ImVec4(1, 1, 1, 1)), 1.8f);
                dl->AddLine(ImVec2(c.x - 0.8f, c.y + 2.8f), ImVec2(c.x + 3.8f, c.y - 2.6f), EditorTheme::ToCol32(ImVec4(1, 1, 1, 1)), 1.8f);
            }

            ImGui::PopID();
            return result;
        }

        bool DrawNavRow(ImGuiID id, const char* label, int count, bool selected, float rowWidth, int iconKind) {
            const auto& pal = EditorTheme::GetPalette();
            ImGui::PushID(static_cast<int>(id));
            const ImVec2 pos = ImGui::GetCursorScreenPos();
            const float rowH = 40.0f;
            const bool clicked = ImGui::InvisibleButton("##NavRow", ImVec2(rowWidth, rowH));
            const bool hovered = ImGui::IsItemHovered();

            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec2 pMin = pos;
            const ImVec2 pMax(pos.x + rowWidth, pos.y + rowH);
            if (selected) {
                dl->AddRectFilled(pMin, pMax, EditorTheme::ToCol32(WithAlpha(pal.accentPrimary, 0.20f)), 5.0f);
                dl->AddRectFilled(ImVec2(pMin.x, pMin.y + 6.0f), ImVec2(pMin.x + 3.0f, pMax.y - 6.0f),
                                  EditorTheme::ToCol32(pal.accentHover), 1.5f);
            } else if (hovered) {
                dl->AddRectFilled(pMin, pMax, EditorTheme::ToCol32(pal.cardHover), 5.0f);
            }

            const ImU32 iconCol = EditorTheme::ToCol32(selected ? pal.accentHover : pal.textMuted);
            const ImVec2 center(pos.x + 20.0f, pos.y + rowH * 0.5f);
            if (iconKind == 0) {
                dl->AddCircle(center, 6.5f, iconCol, 16, 1.5f);
                dl->AddLine(center, ImVec2(center.x, center.y - 3.8f), iconCol, 1.5f);
                dl->AddLine(center, ImVec2(center.x + 3.0f, center.y + 1.4f), iconCol, 1.5f);
            } else if (iconKind == 1) {
                dl->AddRect(ImVec2(center.x - 6.5f, center.y - 4.8f), ImVec2(center.x + 6.5f, center.y + 5.8f), iconCol, 2.0f, 0, 1.5f);
                dl->AddLine(ImVec2(center.x - 6.5f, center.y - 1.8f), ImVec2(center.x + 6.5f, center.y - 1.8f), iconCol, 1.5f);
            } else {
                dl->AddLine(ImVec2(center.x - 5.0f, center.y), ImVec2(center.x + 5.0f, center.y), iconCol, 1.7f);
                dl->AddLine(ImVec2(center.x, center.y - 5.0f), ImVec2(center.x, center.y + 5.0f), iconCol, 1.7f);
            }

            const float textY = pos.y + (rowH - ImGui::GetFontSize()) * 0.5f;
            const ImVec4 textCol = selected ? pal.textPrimary : (hovered ? pal.textPrimary : pal.textMuted);
            dl->AddText(ImVec2(pos.x + 38.0f, textY), EditorTheme::ToCol32(textCol), label);
            if (count >= 0) {
                char buf[16]{};
                std::snprintf(buf, sizeof(buf), "%d", count);
                const float cw = ImGui::CalcTextSize(buf).x;
                dl->AddText(ImVec2(pMax.x - 12.0f - cw, textY), EditorTheme::ToCol32(pal.textMuted), buf);
            }

            ImGui::PopID();
            return clicked;
        }
    }

    void ProjectModal::RefreshProjectLists(const EditorContext& ctx) {
        const size_t limit = static_cast<size_t>(std::clamp(ctx.preferences.maxRecentProjects, 1, 50));
        m_RecentProjects = ProjectManager::GetRecentProjects(limit);
        m_TrackedProjects = ProjectManager::GetAllTrackedProjects();
        m_Templates = ProjectManager::DiscoverTemplates();
        m_ListsLoaded = true;
    }

    void ProjectModal::OpenProject(EditorContext& ctx, const std::filesystem::path& rprojPath, bool insidePopup) {
        if (rprojPath.empty() || !ctx.openProjectFn) {
            return;
        }
        ctx.openProjectFn(rprojPath);
        RefreshProjectLists(ctx);
        if (insidePopup) {
            ImGui::CloseCurrentPopup();
        }
    }

    void ProjectModal::CreateProject(EditorContext& ctx, bool insidePopup) {
        if (m_Templates.empty() || !m_CanCreateProject) {
            return;
        }
        const int idx = std::clamp(m_SelectedTemplateIdx, 0, static_cast<int>(m_Templates.size()) - 1);
        const std::string name = TrimCopy(m_NewProjectName);
        if (!IsValidProjectName(name)) {
            m_LastError = "Project name is not valid.";
            return;
        }
        auto res = ProjectManager::CreateProjectFromTemplate(
            m_Templates[idx].templateDir,
            name,
            std::filesystem::path(m_NewProjectLocation));
        if (res) {
            m_LastError.clear();
            RefreshProjectLists(ctx);
            if (ctx.openProjectFn) {
                ctx.openProjectFn(res->projectFilePath);
            }
            if (insidePopup) {
                ImGui::CloseCurrentPopup();
            }
        } else {
            m_LastError = res.error().message;
            RV_ERROR("Project creation failed: {}", m_LastError);
        }
    }

    void ProjectModal::DrawSidebar(const EditorContext& ctx, float width, float height) {
        const auto& pal = EditorTheme::GetPalette();
        ImGui::PushStyleColor(ImGuiCol_ChildBg, pal.subPanelBg);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 16.0f));
        if (ImGui::BeginChild("##PBSidebar", ImVec2(width, height), ImGuiChildFlags_None,
                              ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec2 wp = ImGui::GetWindowPos();
            const ImVec2 ws = ImGui::GetWindowSize();
            dl->AddLine(ImVec2(wp.x + ws.x - 0.5f, wp.y), ImVec2(wp.x + ws.x - 0.5f, wp.y + ws.y),
                        EditorTheme::ToCol32(pal.border));

            // Compact Rvelent branding at top of sidebar (no duplicate OS titlebar)
            const ImVec2 logoPos = ImGui::GetCursorScreenPos();
            const ImVec2 markMin(logoPos.x, logoPos.y + 1.0f);
            const ImVec2 markMax(markMin.x + 22.0f, markMin.y + 22.0f);
            dl->AddRectFilledMultiColor(markMin, markMax,
                                        EditorTheme::ToCol32(pal.accentHover), EditorTheme::ToCol32(pal.accentHover),
                                        EditorTheme::ToCol32(pal.accentPrimary), EditorTheme::ToCol32(pal.accentPrimary));
            const float markFont = ImGui::GetFontSize() * 0.92f;
            const ImVec2 markTs = ImGui::CalcTextSize("R");
            dl->AddText(ImGui::GetFont(), markFont,
                        ImVec2(markMin.x + (22.0f - markTs.x * 0.92f) * 0.5f, markMin.y + 2.5f),
                        EditorTheme::ToCol32(ImVec4(1, 1, 1, 1)), "R");
            dl->AddText(ImVec2(markMax.x + 10.0f, logoPos.y + 3.0f), EditorTheme::ToCol32(pal.textPrimary), "RVELENT");
            ImGui::Dummy(ImVec2(0.0f, 34.0f));

            const float rowW = width - 28.0f;
            ImGui::TextDisabled("PROJECTS");
            ImGui::Dummy(ImVec2(0.0f, 4.0f));
            if (DrawNavRow(ImGui::GetID("##NavRecent"), "Recent", static_cast<int>(m_RecentProjects.size()),
                           m_BrowserTabIdx == 0, rowW, 0)) {
                m_BrowserTabIdx = 0;
                m_Search[0] = '\0';
            }
            ImGui::Dummy(ImVec2(0.0f, 2.0f));
            if (DrawNavRow(ImGui::GetID("##NavAll"), "All Projects", static_cast<int>(m_TrackedProjects.size()),
                           m_BrowserTabIdx == 1, rowW, 1)) {
                m_BrowserTabIdx = 1;
                m_Search[0] = '\0';
            }
            ImGui::Dummy(ImVec2(0.0f, 10.0f));
            ImGui::TextDisabled("CREATE");
            ImGui::Dummy(ImVec2(0.0f, 4.0f));
            if (DrawNavRow(ImGui::GetID("##NavNew"), "Templates", static_cast<int>(m_Templates.size()),
                           m_BrowserTabIdx == 2, rowW, 2)) {
                m_BrowserTabIdx = 2;
                m_Search[0] = '\0';
                m_LastError.clear();
            }

            const float infoH = 82.0f;
            const float targetY = height - infoH;
            if (targetY > ImGui::GetCursorPosY() + 8.0f) {
                ImGui::SetCursorPosY(targetY);
            }
            ImGui::Separator();
            ImGui::Dummy(ImVec2(0.0f, 4.0f));
            ImGui::TextDisabled("DEFAULT LOCATION");
            const std::string rootStr = VFS::GetProjectsRoot().generic_string();
            const std::string shownRoot = Ellipsize(rootStr, rowW);
            ImGui::TextDisabled("%s", shownRoot.c_str());
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", rootStr.c_str());
            }
            (void)ctx;
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
    }

    void ProjectModal::DrawHeader(float headerHeight) {
        const char* title = "Recent Projects";
        const char* subtitle = "Projects you opened recently.";
        if (m_BrowserTabIdx == 1) {
            title = "All Projects";
            subtitle = "Tracked projects across disk and your default Rvelent Projects folder.";
        } else if (m_BrowserTabIdx == 2) {
            title = "New Project From Template";
            subtitle = "Pick a template below, choose your destination folder and project name, then create.";
        }

        const auto& pal = EditorTheme::GetPalette();
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(22.0f, 14.0f));
        if (ImGui::BeginChild("##PBHeader", ImVec2(0.0f, headerHeight), ImGuiChildFlags_None,
                              ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
            if (ImGui::BeginTable("##PBHeaderTbl", 2, ImGuiTableFlags_SizingStretchProp)) {
                ImGui::TableSetupColumn("Title", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("Search", ImGuiTableColumnFlags_WidthFixed, 250.0f);
                ImGui::TableNextRow();

                ImGui::TableSetColumnIndex(0);
                ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.35f);
                ImGui::TextUnformatted(title);
                ImGui::PopFont();
                ImGui::TextDisabled("%s", subtitle);

                ImGui::TableSetColumnIndex(1);
                if (m_BrowserTabIdx != 2) {
                    ImGui::Dummy(ImVec2(0.0f, 6.0f));
                    ImGui::SetNextItemWidth(-1.0f);
                    ImGui::InputTextWithHint("##PBProjectSearch", "Search projects...", m_Search, sizeof(m_Search));
                }
                ImGui::EndTable();
            }

            const ImVec2 wp = ImGui::GetWindowPos();
            const ImVec2 ws = ImGui::GetWindowSize();
            ImGui::GetWindowDrawList()->AddLine(
                ImVec2(wp.x, wp.y + ws.y - 0.5f),
                ImVec2(wp.x + ws.x, wp.y + ws.y - 0.5f),
                EditorTheme::ToCol32(pal.border));
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
    }

    void ProjectModal::DrawProjectList(EditorContext& ctx, bool insidePopup, float contentHeight) {
        const auto& pal = EditorTheme::GetPalette();
        m_SelectedOpenPath.clear();
        m_SelectedIsMissing = false;
        m_CanOpenSelected = false;
        m_FooterStatus.clear();

        const auto& source = (m_BrowserTabIdx == 0) ? m_RecentProjects : m_TrackedProjects;
        int& selectedIdx = (m_BrowserTabIdx == 0) ? m_SelectedRecentIdx : m_SelectedTrackedIdx;

        std::vector<int> visible;
        visible.reserve(source.size());
        for (int i = 0; i < static_cast<int>(source.size()); ++i) {
            const auto& p = source[i];
            if (m_Search[0] == '\0' ||
                EditorTheme::ContainsCaseInsensitive(p.name, m_Search) ||
                EditorTheme::ContainsCaseInsensitive(p.description, m_Search) ||
                EditorTheme::ContainsCaseInsensitive(p.rprojPath.generic_string(), m_Search)) {
                visible.push_back(i);
            }
        }
        if (visible.empty()) {
            selectedIdx = 0;
        } else {
            selectedIdx = std::clamp(selectedIdx, 0, static_cast<int>(visible.size()) - 1);
        }

        std::vector<BrowserCard> cards;
        cards.reserve(visible.size());
        for (int srcIdx : visible) {
            const auto& p = source[srcIdx];
            BrowserCard card;
            card.name = p.name.empty() ? p.rprojPath.stem().string() : p.name;
            const bool missing = !p.existsOnDisk;
            card.description = p.description.empty() ? (missing ? "Project file not found at this path." : std::string()) : p.description;
            card.location = p.projectDir.generic_string();
            card.footerRight = missing ? std::string() : FormatRelativeTime(p.lastOpenedEpochSec);
            card.missing = missing;
            cards.push_back(std::move(card));
        }

        if (!visible.empty()) {
            const auto& entry = source[visible[selectedIdx]];
            m_SelectedOpenPath = entry.rprojPath;
            m_SelectedIsMissing = !entry.existsOnDisk;
            m_CanOpenSelected = entry.existsOnDisk;
            m_FooterStatus = entry.rprojPath.generic_string();
            if (m_SelectedIsMissing) {
                m_FooterStatus += " (Missing)";
            }
        } else if (source.empty()) {
            m_FooterStatus = (m_BrowserTabIdx == 0) ? "No recent projects yet" : "No projects found yet";
        } else {
            m_FooterStatus = "No matching projects";
        }

        std::filesystem::path pendingOpenPath;
        std::filesystem::path pendingRemovePath;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(22.0f, 16.0f));
        if (ImGui::BeginChild("##PBProjectScroll", ImVec2(0.0f, contentHeight), ImGuiChildFlags_None, ImGuiWindowFlags_None)) {
            if (visible.empty()) {
                const char* heading = source.empty()
                    ? (m_BrowserTabIdx == 0 ? "No recent projects yet" : "No projects tracked yet")
                    : "No projects match your search";
                const char* sub = source.empty()
                    ? "Create a new project from a template or browse for an existing .rproj file."
                    : "Try a different project name, description, or path.";

                ImGui::Dummy(ImVec2(0.0f, std::max(28.0f, contentHeight * 0.20f)));
                const float winW = ImGui::GetWindowWidth();
                ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.18f);
                const float headingW = ImGui::CalcTextSize(heading).x;
                ImGui::SetCursorPosX(std::max(22.0f, (winW - headingW) * 0.5f));
                ImGui::TextUnformatted(heading);
                ImGui::PopFont();

                const float subW = ImGui::CalcTextSize(sub).x;
                if (subW < winW - 44.0f) {
                    ImGui::SetCursorPosX((winW - subW) * 0.5f);
                    ImGui::TextDisabled("%s", sub);
                } else {
                    ImGui::TextWrapped("%s", sub);
                }

                ImGui::Dummy(ImVec2(0.0f, 14.0f));
                const float btnW1 = 150.0f;
                const float btnW2 = 120.0f;
                const float gap = 10.0f;
                const float totalW = source.empty() ? (btnW1 + btnW2 + gap) : btnW2;
                ImGui::SetCursorPosX(std::max(22.0f, (winW - totalW) * 0.5f));
                if (source.empty()) {
                    if (EditorWidgets::AccentButton("New Project...", true, ImVec2(btnW1, 30.0f))) {
                        m_BrowserTabIdx = 2;
                        m_Search[0] = '\0';
                    }
                    ImGui::SameLine(0.0f, gap);
                    if (ImGui::Button("Browse .rproj...", ImVec2(btnW2, 30.0f)) && ctx.browseProjectDialogFn) {
                        ctx.browseProjectDialogFn();
                    }
                } else {
                    if (ImGui::Button("Clear Search", ImVec2(btnW2, 30.0f))) {
                        m_Search[0] = '\0';
                    }
                }
            } else {
                const float availW = ImGui::GetContentRegionAvail().x;
                const float gap = 16.0f;
                const float minCardW = 280.0f;
                const int cols = std::max(1, static_cast<int>((availW + gap) / (minCardW + gap)));
                const float cardW = (availW - gap * static_cast<float>(cols - 1)) / static_cast<float>(cols);
                const float cardH = 228.0f;
                const int total = static_cast<int>(cards.size());
                const int rows = (total + cols - 1) / cols;
                const float totalH = static_cast<float>(rows) * cardH + static_cast<float>(std::max(0, rows - 1)) * gap;
                const ImVec2 gridOrigin = ImGui::GetCursorScreenPos();

                ImGui::Dummy(ImVec2(1.0f, totalH + 4.0f));

                for (int i = 0; i < total; ++i) {
                    const int row = i / cols;
                    const int col = i % cols;
                    ImGui::SetCursorScreenPos(ImVec2(
                        gridOrigin.x + static_cast<float>(col) * (cardW + gap),
                        gridOrigin.y + static_cast<float>(row) * (cardH + gap)));
                    const bool selected = (i == selectedIdx);
                    const CardInteraction inter = DrawProjectCard(static_cast<ImGuiID>(i + 1), cards[i], ImVec2(cardW, cardH), selected);
                    if (inter.clicked || inter.rightClicked) {
                        selectedIdx = i;
                    }
                    if (inter.activated && !cards[i].missing) {
                        selectedIdx = i;
                        pendingOpenPath = source[visible[i]].rprojPath;
                    }
                    const std::string popupMenuId = "##ProjCardCtx" + std::to_string(i);
                    if (inter.rightClicked) {
                        ImGui::OpenPopup(popupMenuId.c_str());
                    }
                    if (ImGui::BeginPopup(popupMenuId.c_str())) {
                        if (!cards[i].missing && ImGui::MenuItem("Open Project")) {
                            pendingOpenPath = source[visible[i]].rprojPath;
                        }
                        if (ImGui::MenuItem("Remove from List")) {
                            pendingRemovePath = source[visible[i]].rprojPath;
                        }
                        ImGui::EndPopup();
                    }
                }
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();

        if (!pendingRemovePath.empty()) {
            ProjectManager::RemoveTrackedProject(pendingRemovePath);
            RefreshProjectLists(ctx);
        }
        if (!pendingOpenPath.empty()) {
            OpenProject(ctx, pendingOpenPath, insidePopup);
        }
        if (visible.empty()) {
            m_SelectedOpenPath.clear();
            m_SelectedIsMissing = false;
            m_CanOpenSelected = false;
        }
    }

    void ProjectModal::DrawNewProjectForm(EditorContext& ctx, float contentHeight) {
        const auto& pal = EditorTheme::GetPalette();
        if (m_NewProjectLocation[0] == '\0') {
            const std::string defaultLoc = VFS::GetProjectsRoot().generic_string();
            std::snprintf(m_NewProjectLocation, sizeof(m_NewProjectLocation), "%s", defaultLoc.c_str());
        }
        if (m_Templates.empty()) {
            m_SelectedTemplateIdx = 0;
        } else {
            m_SelectedTemplateIdx = std::clamp(m_SelectedTemplateIdx, 0, static_cast<int>(m_Templates.size()) - 1);
        }

        const float formH = std::min(kCreateBarHeight, contentHeight * 0.45f);
        const float gridH = std::max(120.0f, contentHeight - formH);

        // Full-width Template Picker Grid
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(22.0f, 16.0f));
        if (ImGui::BeginChild("##PBTemplates", ImVec2(0.0f, gridH), ImGuiChildFlags_None, ImGuiWindowFlags_None)) {
            if (m_Templates.empty()) {
                ImGui::TextWrapped("No project templates were found in the engine Templates directory.");
            } else {
                const float availW = ImGui::GetContentRegionAvail().x;
                const float gap = 16.0f;
                const float minCardW = 280.0f;
                const int cols = std::max(1, static_cast<int>((availW + gap) / (minCardW + gap)));
                const float cardW = (availW - gap * static_cast<float>(cols - 1)) / static_cast<float>(cols);
                const float cardH = 204.0f;
                const int total = static_cast<int>(m_Templates.size());
                const int rows = (total + cols - 1) / cols;
                const float totalH = static_cast<float>(rows) * cardH + static_cast<float>(std::max(0, rows - 1)) * gap;
                const ImVec2 gridOrigin = ImGui::GetCursorScreenPos();

                ImGui::Dummy(ImVec2(1.0f, totalH + 4.0f));
                for (int i = 0; i < total; ++i) {
                    const int row = i / cols;
                    const int col = i % cols;
                    ImGui::SetCursorScreenPos(ImVec2(
                        gridOrigin.x + static_cast<float>(col) * (cardW + gap),
                        gridOrigin.y + static_cast<float>(row) * (cardH + gap)));
                    const CardInteraction inter = DrawTemplateCard(
                        static_cast<ImGuiID>(i + 1), m_Templates[i], ImVec2(cardW, cardH), i == m_SelectedTemplateIdx);
                    if (inter.clicked) {
                        m_SelectedTemplateIdx = i;
                        m_LastError.clear();
                    }
                }
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();

        // Bottom Creation Bar (Location + Folder Browse + Name)
        ImGui::PushStyleColor(ImGuiCol_ChildBg, pal.subPanelBg);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(22.0f, 12.0f));
        if (ImGui::BeginChild("##PBNewProjForm", ImVec2(0.0f, formH), ImGuiChildFlags_None,
                              ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
            const ImVec2 wp = ImGui::GetWindowPos();
            const ImVec2 ws = ImGui::GetWindowSize();
            ImGui::GetWindowDrawList()->AddLine(
                ImVec2(wp.x, wp.y + 0.5f), ImVec2(wp.x + ws.x, wp.y + 0.5f),
                EditorTheme::ToCol32(pal.border));

            if (EditorComponents::BeginKeyValueTable("PBNewProjTbl", 128.0f)) {
                EditorComponents::KeyValueLabel("Location");
                const bool hasFolderPicker = static_cast<bool>(ctx.browseFolderDialogFn);
                ImGui::SetNextItemWidth(hasFolderPicker ? -98.0f : -1.0f);
                if (ImGui::InputTextWithHint("##NewProjLocation", "Projects parent folder", m_NewProjectLocation, sizeof(m_NewProjectLocation))) {
                    m_LastError.clear();
                }
                if (hasFolderPicker) {
                    ImGui::SameLine(0.0f, 8.0f);
                    if (ImGui::Button("Browse...", ImVec2(90.0f, 0.0f))) {
                        ctx.browseFolderDialogFn(std::filesystem::path(m_NewProjectLocation), [this](const std::filesystem::path& picked) {
                            std::snprintf(m_NewProjectLocation, sizeof(m_NewProjectLocation), "%s", picked.generic_string().c_str());
                            m_LastError.clear();
                        });
                    }
                }

                EditorComponents::KeyValueLabel("Project Name");
                ImGui::SetNextItemWidth(-1.0f);
                if (ImGui::InputTextWithHint("##NewProjName", "MyRvelentGame", m_NewProjectName, sizeof(m_NewProjectName))) {
                    m_LastError.clear();
                }

                EditorComponents::EndKeyValueTable();
            }

            const std::string trimmedName = TrimCopy(m_NewProjectName);
            const std::filesystem::path parentPath(m_NewProjectLocation);
            const std::filesystem::path targetPath = trimmedName.empty() ? parentPath : (parentPath / trimmedName);

            m_ValidationMessage.clear();
            if (m_Templates.empty()) {
                m_ValidationMessage = "No project template is available.";
            } else if (trimmedName.empty()) {
                m_ValidationMessage = "Enter a project name.";
            } else if (!IsValidProjectName(trimmedName)) {
                m_ValidationMessage = "Project name cannot contain \\ / : * ? \" < > | characters.";
            } else if (m_NewProjectLocation[0] == '\0') {
                m_ValidationMessage = "Choose a destination location.";
            } else {
                std::error_code ec;
                if (std::filesystem::exists(targetPath, ec)) {
                    m_ValidationMessage = "A folder with this name already exists at that location.";
                }
            }
            m_CanCreateProject = m_ValidationMessage.empty();

            ImGui::Spacing();
            if (!m_LastError.empty()) {
                ImGui::TextColored(ImVec4(0.95f, 0.40f, 0.40f, 1.0f), "Creation failed: %s", m_LastError.c_str());
            } else if (!m_ValidationMessage.empty()) {
                ImGui::TextColored(pal.warningText, "%s", m_ValidationMessage.c_str());
            } else {
                const std::string destStr = "Creates: " + (targetPath / (trimmedName + ".rproj")).generic_string();
                ImGui::TextDisabled("%s", Ellipsize(destStr, std::max(120.0f, ImGui::GetContentRegionAvail().x)).c_str());
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
    }

    void ProjectModal::DrawFooter(EditorContext& ctx, bool startupMode, bool insidePopup, float footerHeight) {
        const auto& pal = EditorTheme::GetPalette();
        struct FooterButton {
            const char* label;
            float width;
            int kind; // 0 = neutral, 1 = accent, 2 = green add
            bool enabled;
        };
        std::vector<FooterButton> buttons;
        if (m_BrowserTabIdx == 2) {
            buttons.push_back({startupMode ? "Exit" : "Cancel", 92.0f, 0, true});
            buttons.push_back({"Create Project", 156.0f, 2, m_CanCreateProject});
        } else {
            if (!m_SelectedOpenPath.empty()) {
                buttons.push_back({"Remove", 92.0f, 0, true});
            }
            buttons.push_back({"Browse .rproj...", 128.0f, 0, static_cast<bool>(ctx.browseProjectDialogFn)});
            buttons.push_back({startupMode ? "Exit" : "Cancel", 92.0f, 0, true});
            buttons.push_back({"Open Project", 142.0f, 1, m_CanOpenSelected});
        }

        const float spacing = 8.0f;
        float totalW = 0.0f;
        for (const auto& b : buttons) {
            totalW += b.width;
        }
        totalW += spacing * static_cast<float>(buttons.empty() ? 0 : buttons.size() - 1);

        const char* statusText = m_BrowserTabIdx == 2
            ? (m_Templates.empty() ? "No templates available" : "Templates are copied into your new project folder.")
            : m_FooterStatus.c_str();

        ImGui::PushStyleColor(ImGuiCol_ChildBg, pal.subPanelBg);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        if (ImGui::BeginChild("##PBFooter", ImVec2(0.0f, footerHeight), ImGuiChildFlags_None,
                              ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
            const ImVec2 wp = ImGui::GetWindowPos();
            const float winW = ImGui::GetWindowWidth();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddLine(ImVec2(wp.x, wp.y + 0.5f), ImVec2(wp.x + winW, wp.y + 0.5f),
                        EditorTheme::ToCol32(pal.border));

            const float startX = winW - 22.0f - totalW;
            const float statusMaxW = std::max(0.0f, startX - 40.0f);
            if (statusMaxW > 40.0f && statusText && statusText[0] != '\0') {
                const std::string shown = Ellipsize(statusText, statusMaxW);
                dl->AddText(ImVec2(wp.x + 22.0f, wp.y + (footerHeight - ImGui::GetFontSize()) * 0.5f - 1.0f),
                            EditorTheme::ToCol32(pal.textMuted), shown.c_str());
            }

            const float btnH = 30.0f;
            const float btnY = (footerHeight - btnH) * 0.5f;
            float x = startX;
            for (const auto& b : buttons) {
                ImGui::SetCursorPos(ImVec2(x, btnY));
                bool clicked = false;
                if (!b.enabled) {
                    ImGui::BeginDisabled();
                }
                if (b.kind == 1) {
                    clicked = EditorWidgets::AccentButton(b.label, true, ImVec2(b.width, btnH));
                } else if (b.kind == 2) {
                    clicked = EditorWidgets::GreenAddButton(b.label, ImVec2(b.width, btnH));
                } else {
                    clicked = ImGui::Button(b.label, ImVec2(b.width, btnH));
                }
                if (!b.enabled) {
                    ImGui::EndDisabled();
                }

                if (clicked) {
                    const std::string_view lbl(b.label);
                    if (lbl == "Exit") {
                        if (ctx.engine) {
                            ctx.engine->RequestExit();
                        }
                    } else if (lbl == "Cancel") {
                        ImGui::CloseCurrentPopup();
                    } else if (lbl == "Remove") {
                        ProjectManager::RemoveTrackedProject(m_SelectedOpenPath);
                        RefreshProjectLists(ctx);
                    } else if (lbl == "Browse .rproj...") {
                        if (ctx.browseProjectDialogFn) {
                            ctx.browseProjectDialogFn();
                        }
                    } else if (lbl == "Open Project") {
                        if (m_CanOpenSelected) {
                            OpenProject(ctx, m_SelectedOpenPath, insidePopup);
                        }
                    } else if (lbl == "Create Project") {
                        if (m_CanCreateProject) {
                            CreateProject(ctx, insidePopup);
                        }
                    }
                }
                x += b.width + spacing;
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
    }

    void ProjectModal::DrawMain(EditorContext& ctx, bool startupMode, bool insidePopup, const ImVec2& size) {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        if (ImGui::BeginChild("##PBMain", size, ImGuiChildFlags_None,
                              ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
            const float contentH = std::max(160.0f, size.y - kHeaderHeight - kFooterHeight);
            DrawHeader(kHeaderHeight);
            if (m_BrowserTabIdx == 2) {
                DrawNewProjectForm(ctx, contentH);
            } else {
                DrawProjectList(ctx, insidePopup, contentH);
            }
            DrawFooter(ctx, startupMode, insidePopup, kFooterHeight);
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
    }

    void ProjectModal::DrawBrowserLayout(EditorContext& ctx, bool startupMode, bool insidePopup) {
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        const float sidebarW = std::clamp(avail.x * 0.21f, 196.0f, 236.0f);
        const ImVec2 startPos = ImGui::GetCursorPos();

        DrawSidebar(ctx, sidebarW, avail.y);
        ImGui::SetCursorPos(ImVec2(startPos.x + sidebarW, startPos.y));
        DrawMain(ctx, startupMode, insidePopup, ImVec2(std::max(1.0f, avail.x - sidebarW), avail.y));
    }

    void ProjectModal::DrawProjectBrowser(EditorContext& ctx, bool startupMode) {
        if (!m_ListsLoaded) {
            RefreshProjectLists(ctx);
        }
        const auto& pal = EditorTheme::GetPalette();
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->WorkPos, ImGuiCond_Always);
        ImGui::SetNextWindowSize(vp->WorkSize, ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, pal.windowBg);

        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus;
        if (m_StartupWindow.Begin("##RvelentProjectBrowserStartup", flags)) {
            m_StartupWindow.DrawDirect(ctx, [this, startupMode, &pal](EditorContext& browserCtx) {
                constexpr float kTitleBarH = 36.0f;
                const float winW = ImGui::GetWindowWidth();
                const float winH = ImGui::GetWindowHeight();
                const ImVec2 winPos = ImGui::GetWindowPos();
                ImDrawList* dl = ImGui::GetWindowDrawList();

                // Dedicated top titlebar strip so window controls never overlap Project Browser content.
                dl->AddRectFilled(winPos, ImVec2(winPos.x + winW, winPos.y + kTitleBarH),
                                  EditorTheme::ToCol32(ImVec4(0.067f, 0.070f, 0.078f, 1.00f)));
                dl->AddLine(ImVec2(winPos.x, winPos.y + kTitleBarH - 1.0f),
                            ImVec2(winPos.x + winW, winPos.y + kTitleBarH - 1.0f),
                            EditorTheme::ToCol32(pal.border), 1.0f);

                ImGui::SetCursorPos(ImVec2(14.0f, 0.0f));
                ImGui::AlignTextToFramePadding();
                ImGui::SetCursorPosY((kTitleBarH - ImGui::GetTextLineHeight()) * 0.5f);
                ImGui::TextColored(pal.accentHover, "Rvelent");
                ImGui::SameLine(0.0f, 8.0f);
                ImGui::TextDisabled("—  Project Browser");

                Window::DrawControls(browserCtx, kTitleBarH, 0.0f);

                ImGui::SetCursorPos(ImVec2(0.0f, kTitleBarH));
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 14.0f));
                if (ImGui::BeginChild("##PBStartupBody", ImVec2(winW, std::max(1.0f, winH - kTitleBarH)),
                                      ImGuiChildFlags_AlwaysUseWindowPadding,
                                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
                    DrawBrowserLayout(browserCtx, startupMode, false);
                }
                ImGui::EndChild();
                ImGui::PopStyleVar();
                Window::DrawBorder();
            });
        }
        m_StartupWindow.End();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(3);
    }

    void ProjectModal::Draw(EditorContext& ctx) {
        const auto& pal = EditorTheme::GetPalette();
        const char* popupTitle = "Project Browser";

        if (ctx.openProjectBrowserModal) {
            ctx.openProjectBrowserModal = false;
            m_BrowserTabIdx = std::clamp(ctx.requestedProjectTab, 0, 2);
            m_Search[0] = '\0';
            m_LastError.clear();
            m_ValidationMessage.clear();
            RefreshProjectLists(ctx);
            ImGui::OpenPopup(popupTitle);
        }
        if (ctx.closeProjectBrowserModal && !ImGui::IsPopupOpen(popupTitle)) {
            ctx.closeProjectBrowserModal = false;
        }

        const ImGuiViewport* vp = ImGui::GetMainViewport();
        const ImVec2 winSize(
            std::min(1040.0f, std::max(720.0f, vp->WorkSize.x - 64.0f)),
            std::min(660.0f, std::max(500.0f, vp->WorkSize.y - 64.0f)));
        ImGui::SetNextWindowPos(
            ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y * 0.5f),
            ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(winSize, ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 14.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, pal.windowBg);
        ImGui::PushStyleColor(ImGuiCol_PopupBg, pal.windowBg);
        ImGui::PushStyleColor(ImGuiCol_Border, pal.border);

        bool modalOpen = true;
        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
        if (ImGui::BeginPopupModal(popupTitle, &modalOpen, flags)) {
            if (ctx.closeProjectBrowserModal || !modalOpen) {
                ctx.closeProjectBrowserModal = false;
                ImGui::CloseCurrentPopup();
            } else {
                DrawBrowserLayout(ctx, false, true);
                if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
                    ImGui::CloseCurrentPopup();
                }
            }
            ImGui::EndPopup();
        }
        ImGui::PopStyleColor(3);
        ImGui::PopStyleVar(3);
    }

}
