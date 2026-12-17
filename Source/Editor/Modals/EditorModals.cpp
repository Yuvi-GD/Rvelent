#include "Editor/Modals/EditorModals.h"

#include <algorithm>
#include <functional>
#include <string>
#include <vector>
#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Editor/Core/EditorWidgets.h"

namespace Rvelent {

    namespace {
        struct LevelCardItem {
            std::string title;
            std::string subtitle;
            std::string description;
            ImVec4 accent;
        };

        void DrawCardGridWithInspector(
            const char* tableId,
            const std::vector<LevelCardItem>& items,
            int& selectedIdx,
            float bodyH,
            const std::function<void(int)>& onDoubleClick = {}) {

            const auto& pal = EditorTheme::GetPalette();
            if (!items.empty() && (selectedIdx < 0 || selectedIdx >= static_cast<int>(items.size()))) {
                selectedIdx = 0;
            }

            if (ImGui::BeginTable(tableId, 2, ImGuiTableFlags_BordersInnerV)) {
                ImGui::TableSetupColumn("Cards", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("Inspector", ImGuiTableColumnFlags_WidthFixed, 230.0f);
                ImGui::TableNextRow();

                ImGui::TableSetColumnIndex(0);
                ImGui::BeginChild("CardsGrid", ImVec2(0.0f, bodyH));
                if (items.empty()) {
                    ImGui::TextDisabled("No items found.");
                } else {
                    constexpr float cardW = 176.0f;
                    constexpr float cardH = 84.0f;
                    const int cols = std::max(1, static_cast<int>(ImGui::GetContentRegionAvail().x / (cardW + 10.0f)));
                    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
                        if (i % cols != 0) ImGui::SameLine(0.0f, 10.0f);
                        const auto& item = items[i];
                        const bool sel = (i == selectedIdx);

                        ImGui::PushID(i);
                        const ImVec2 pos = ImGui::GetCursorScreenPos();
                        if (ImGui::InvisibleButton("##Card", ImVec2(cardW, cardH))) {
                            selectedIdx = i;
                        }
                        const bool hovered = ImGui::IsItemHovered();
                        if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && onDoubleClick) {
                            onDoubleClick(i);
                        }

                        ImDrawList* dl = ImGui::GetWindowDrawList();
                        const ImVec2 pMax(pos.x + cardW, pos.y + cardH);
                        const ImVec4 bg = sel ? pal.cardSelectedBg : (hovered ? pal.cardHover : pal.cardBg);
                        const ImVec4 brd = sel ? pal.selectionBorder : pal.cardBorder;
                        dl->AddRectFilled(pos, pMax, EditorTheme::ToCol32(bg), 4.0f);
                        dl->AddRectFilled(pos, ImVec2(pMax.x, pos.y + 3.0f), EditorTheme::ToCol32(item.accent), 4.0f, ImDrawFlags_RoundCornersTop);
                        dl->AddRect(pos, pMax, EditorTheme::ToCol32(brd), 4.0f, 0, sel ? 1.5f : 1.0f);

                        dl->AddText(ImVec2(pos.x + 12.0f, pos.y + 16.0f),
                                    EditorTheme::ToCol32(pal.textPrimary), item.title.c_str());
                        dl->AddText(ImVec2(pos.x + 12.0f, pos.y + 42.0f), EditorTheme::ToCol32(pal.textMuted), item.subtitle.c_str());
                        ImGui::PopID();
                    }
                }
                ImGui::EndChild();

                ImGui::TableSetColumnIndex(1);
                ImGui::BeginChild("CardsInfo", ImVec2(0.0f, bodyH));
                if (!items.empty()) {
                    const auto& active = items[selectedIdx];
                    ImGui::TextColored(pal.accentHover, "%s", active.title.c_str());
                    ImGui::Separator();
                    ImGui::Spacing();
                    if (!active.description.empty()) {
                        ImGui::TextWrapped("%s", active.description.c_str());
                    }
                }
                ImGui::EndChild();
                ImGui::EndTable();
            }
        }
    }

    void EditorModals::Draw(EditorContext& ctx) {
        if (ctx.openNewLevelModal) {
            ImGui::OpenPopup("New Level");
            ctx.openNewLevelModal = false;
        }
        if (ctx.openNewFolderModal) {
            ImGui::OpenPopup("New Folder");
            ctx.openNewFolderModal = false;
        }

        const auto& pal = EditorTheme::GetPalette();

        // Unified New Level Window (2-column card + inspector + footer)
        ImGui::SetNextWindowSize(ImVec2(760.0f, 440.0f), ImGuiCond_Appearing);
        if (ImGui::BeginPopupModal("New Level", nullptr, ImGuiWindowFlags_NoResize)) {
            const std::vector<LevelCardItem> levelCards{
                {"Blank",       "Empty",     "Clean blank scene with only a starting camera.",                        pal.textMuted},
                {"Basic Lit",   "Starter",   "Atmospheric sky, directional sunlight, and floor platform.",         pal.accentPrimary},
                {"Basic Scene", "Showcase",  "Sky atmosphere, floor platform, directional sun, and sample meshes.", pal.successBadge},
            };

            const float bodyH = std::max(180.0f, ImGui::GetContentRegionAvail().y - 52.0f);
            DrawCardGridWithInspector("NewLevelSplit", levelCards, m_NewLevelTemplateIdx, bodyH, [&](int idx) {
                if (ctx.createLevelFn) {
                    ctx.createLevelFn(m_NewLevelName, static_cast<LevelTemplateKind>(idx), {});
                    ImGui::CloseCurrentPopup();
                }
            });

            ImGui::Separator();
            ImGui::Spacing();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Level Name");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(260.0f);
            const bool enterPressed = ImGui::InputText("##NewLevelName", m_NewLevelName, sizeof(m_NewLevelName), ImGuiInputTextFlags_EnterReturnsTrue);

            ImGui::SameLine();
            if ((EditorWidgets::GreenAddButton("Create", ImVec2(120.0f, 0.0f)) || enterPressed) && ctx.createLevelFn) {
                ctx.createLevelFn(m_NewLevelName, static_cast<LevelTemplateKind>(std::clamp(m_NewLevelTemplateIdx, 0, 2)), {});
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(110.0f, 0.0f))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        // New Folder Window
        if (ImGui::BeginPopupModal("New Folder", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Folder Name");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(240.0f);
            const bool enterPressed = ImGui::InputText("##NewFolderName", m_NewFolderName, sizeof(m_NewFolderName), ImGuiInputTextFlags_EnterReturnsTrue);
            ImGui::Spacing();

            if ((EditorWidgets::GreenAddButton("Create", ImVec2(110.0f, 0.0f)) || enterPressed) && ctx.createFolderFn) {
                ctx.createFolderFn(m_NewFolderName);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(110.0f, 0.0f))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }

}
