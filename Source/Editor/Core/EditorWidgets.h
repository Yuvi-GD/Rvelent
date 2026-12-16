#pragma once

#include <algorithm>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
#include <imgui.h>

#include "Editor/Core/EditorTheme.h"

namespace Rvelent::EditorWidgets {

    struct PickerOption {
        std::string value;    // Stored virtual path or class name
        std::string label;    // Short display name
        std::string subtitle; // Secondary category/path hint
    };

    inline bool GreenAddButton(const char* label = "+ Add", const ImVec2& size = ImVec2(0.0f, 0.0f)) {
        const auto& pal = EditorTheme::GetPalette();
        ImGui::PushStyleColor(ImGuiCol_Button, pal.greenAddBg);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, pal.greenAddHover);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, pal.greenAddActive);
        const bool clicked = ImGui::Button(label, size);
        ImGui::PopStyleColor(3);
        return clicked;
    }

    inline bool AccentButton(const char* label, bool active = true, const ImVec2& size = ImVec2(0.0f, 0.0f)) {
        const auto& pal = EditorTheme::GetPalette();
        if (active) {
            ImGui::PushStyleColor(ImGuiCol_Button, pal.accentPrimary);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, pal.accentHover);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, pal.accentPrimary);
        }
        const bool clicked = ImGui::Button(label, size);
        if (active) {
            ImGui::PopStyleColor(3);
        }
        return clicked;
    }

    // Neutral UE-style slate grey collapsible section header (never bright blue)
    inline bool BeginSection(const char* label, bool defaultOpen = true) {
        const auto& pal = EditorTheme::GetPalette();
        ImGui::PushStyleColor(ImGuiCol_Header, pal.sectionHeader);
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, pal.sectionHeaderHover);
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, pal.sectionHeaderActive);
        const ImGuiTreeNodeFlags flags = defaultOpen ? ImGuiTreeNodeFlags_DefaultOpen : ImGuiTreeNodeFlags_None;
        const bool opened = ImGui::CollapsingHeader(label, flags);
        ImGui::PopStyleColor(3);
        return opened;
    }

    inline bool BeginPropertyTable(const char* id, float labelWidth = 128.0f) {
        if (!ImGui::BeginTable(id, 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_BordersInnerV)) {
            return false;
        }
        ImGui::TableSetupColumn("Property", ImGuiTableColumnFlags_WidthFixed, labelWidth);
        ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
        return true;
    }

    inline void PropertyLabel(const char* label) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(label);
        ImGui::TableSetColumnIndex(1);
        ImGui::SetNextItemWidth(-1.0f);
    }

    inline void EndPropertyTable() {
        ImGui::EndTable();
    }

    inline bool ResetPropertyButton(const char* id, bool show) {
        if (!show) {
            return false;
        }
        ImGui::SameLine(0.0f, 4.0f);
        ImGui::PushID(id);
        const bool clicked = ImGui::SmallButton("Undo");
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Reset property to default");
        }
        ImGui::PopID();
        return clicked;
    }

    inline bool PropertyVec3(const char* label, float* values, float resetValue = 0.0f, float speed = 0.05f, bool* outDeactivated = nullptr) {
        bool changed = false;
        bool deactivated = false;
        const auto& pal = EditorTheme::GetPalette();

        ImGui::PushID(label);
        PropertyLabel(label);

        const float avail = ImGui::GetContentRegionAvail().x;
        const float lineH = ImGui::GetFrameHeight();
        const float btnW = lineH * 0.85f;
        const float itemW = std::max(34.0f, (avail - btnW * 3.0f - 10.0f) / 3.0f);

        auto drawAxis = [&](const char* axis, float& val, const ImVec4& col, const ImVec4& colHover) {
            ImGui::PushStyleColor(ImGuiCol_Button, col);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, colHover);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, col);
            if (ImGui::Button(axis, ImVec2(btnW, lineH))) {
                val = resetValue;
                changed = true;
                deactivated = true;
            }
            ImGui::PopStyleColor(3);
            ImGui::SameLine(0.0f, 2.0f);
            ImGui::SetNextItemWidth(itemW);
            ImGui::PushID(axis);
            if (ImGui::DragFloat("##v", &val, speed, 0.0f, 0.0f, "%.2f")) {
                changed = true;
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                deactivated = true;
            }
            ImGui::PopID();
        };

        drawAxis("X", values[0], pal.axisX, pal.axisXHover);
        ImGui::SameLine(0.0f, 4.0f);
        drawAxis("Y", values[1], pal.axisY, pal.axisYHover);
        ImGui::SameLine(0.0f, 4.0f);
        drawAxis("Z", values[2], pal.axisZ, pal.axisZHover);

        ImGui::PopID();
        if (outDeactivated) {
            *outDeactivated = deactivated;
        }
        return changed;
    }

    /**
     * @brief Searchable Unreal-style asset / class picker dropdown with inline "+ Create / Import" action.
     */
    inline bool SearchablePickerCombo(
        const char* id,
        std::string& currentValue,
        const std::vector<PickerOption>& options,
        const char* emptyDisplay = "None",
        const char* createActionLabel = nullptr,
        const std::function<void()>& onCreateAction = {}) {

        bool changed = false;
        ImGui::PushID(id);

        std::string preview = currentValue.empty() ? std::string(emptyDisplay) : currentValue;
        for (const auto& opt : options) {
            if (opt.value == currentValue) {
                preview = opt.label;
                break;
            }
        }

        static char s_PickerFilter[128]{};
        if (ImGui::BeginCombo("##Picker", preview.c_str(), ImGuiComboFlags_HeightLarge)) {
            if (ImGui::IsWindowAppearing()) {
                s_PickerFilter[0] = '\0';
                ImGui::SetKeyboardFocusHere();
            }

            const float actionW = createActionLabel ? 112.0f : 0.0f;
            ImGui::SetNextItemWidth(createActionLabel ? -(actionW + 6.0f) : -1.0f);
            ImGui::InputTextWithHint("##Filter", "Search...", s_PickerFilter, sizeof(s_PickerFilter));

            if (createActionLabel && onCreateAction) {
                ImGui::SameLine();
                if (GreenAddButton(createActionLabel, ImVec2(-1.0f, 0.0f))) {
                    ImGui::CloseCurrentPopup();
                    onCreateAction();
                }
            }

            ImGui::Separator();
            ImGui::BeginChild("##PickerScroll", ImVec2(320.0f, 220.0f));
            for (const auto& opt : options) {
                const bool match = EditorTheme::ContainsCaseInsensitive(opt.label, s_PickerFilter)
                    || EditorTheme::ContainsCaseInsensitive(opt.subtitle, s_PickerFilter)
                    || EditorTheme::ContainsCaseInsensitive(opt.value, s_PickerFilter);
                if (!match) {
                    continue;
                }

                const bool selected = (opt.value == currentValue);
                if (ImGui::Selectable(opt.label.c_str(), selected)) {
                    if (currentValue != opt.value) {
                        currentValue = opt.value;
                        changed = true;
                    }
                    ImGui::CloseCurrentPopup();
                }
                if (!opt.subtitle.empty()) {
                    ImGui::SameLine();
                    ImGui::TextDisabled("  %s", opt.subtitle.c_str());
                }
            }
            ImGui::EndChild();
            ImGui::EndCombo();
        }

        ImGui::PopID();
        return changed;
    }

    struct ContextMenuEntry {
        enum class Kind { Item, GroupHeader, SubMenu, Separator };
        Kind kind = Kind::Item;
        std::string label;
        std::function<void()> action;
        bool enabled = true;
        std::vector<ContextMenuEntry> children;

        static ContextMenuEntry Header(std::string title) {
            return ContextMenuEntry{Kind::GroupHeader, std::move(title), {}, true, {}};
        }
        static ContextMenuEntry Item(std::string lbl, std::function<void()> fn, bool en = true) {
            return ContextMenuEntry{Kind::Item, std::move(lbl), std::move(fn), en, {}};
        }
        static ContextMenuEntry SubMenu(std::string lbl, std::vector<ContextMenuEntry> sub, bool en = true) {
            return ContextMenuEntry{Kind::SubMenu, std::move(lbl), {}, en, std::move(sub)};
        }
        static ContextMenuEntry Sep() {
            return ContextMenuEntry{Kind::Separator, {}, {}, true, {}};
        }
    };

    inline void OpenPopupBelowLastItem(const char* popupId) {
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        ImGui::SetNextWindowPos(ImVec2(min.x, max.y + 2.0f), ImGuiCond_Always);
        ImGui::OpenPopup(popupId);
    }

    inline void DrawGroupedMenu(const std::vector<ContextMenuEntry>& entries) {
        for (const auto& entry : entries) {
            switch (entry.kind) {
                case ContextMenuEntry::Kind::Separator:
                    ImGui::Separator();
                    break;
                case ContextMenuEntry::Kind::GroupHeader:
                    ImGui::TextDisabled("%s", entry.label.c_str());
                    break;
                case ContextMenuEntry::Kind::Item:
                    if (ImGui::MenuItem(entry.label.c_str(), nullptr, false, entry.enabled) && entry.action) {
                        entry.action();
                    }
                    break;
                case ContextMenuEntry::Kind::SubMenu:
                    if (ImGui::BeginMenu(entry.label.c_str(), entry.enabled)) {
                        DrawGroupedMenu(entry.children);
                        ImGui::EndMenu();
                    }
                    break;
            }
        }
    }

    inline bool SegmentedTabs(const char* const* names, int count, int& activeIndex) {
        bool changed = false;
        for (int i = 0; i < count; ++i) {
            if (i > 0) {
                ImGui::SameLine(0.0f, 6.0f);
            }
            if (AccentButton(names[i], activeIndex == i, ImVec2(0.0f, 28.0f)) && activeIndex != i) {
                activeIndex = i;
                changed = true;
            }
        }
        return changed;
    }

    inline bool SidebarItem(const char* label, bool selected, int count = -1, float height = 24.0f) {
        const ImVec2 cursorStart = ImGui::GetCursorPos();
        const bool clicked = ImGui::Selectable(label, selected, ImGuiSelectableFlags_AllowOverlap, ImVec2(0.0f, height));
        if (count >= 0) {
            char countBuf[16]{};
            std::snprintf(countBuf, sizeof(countBuf), "%d", count);
            const float countW = ImGui::CalcTextSize(countBuf).x;
            const float rightEdge = ImGui::GetWindowContentRegionMax().x;
            ImGui::SameLine();
            ImGui::SetCursorPos(ImVec2(std::max(cursorStart.x + 24.0f, rightEdge - countW - 6.0f), cursorStart.y));
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("%s", countBuf);
        }
        return clicked;
    }

    inline void TagPill(const char* text, const ImVec4& tint) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(tint.x, tint.y, tint.z, 0.16f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(tint.x, tint.y, tint.z, 0.16f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(tint.x, tint.y, tint.z, 0.16f));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(
            std::min(1.0f, tint.x + 0.25f),
            std::min(1.0f, tint.y + 0.25f),
            std::min(1.0f, tint.z + 0.25f),
            1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 2.0f));
        ImGui::SmallButton(text);
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(4);
    }

    inline void MonogramIcon(float size, const char* text, const ImVec4& tint) {
        const ImVec2 iconPos = ImGui::GetCursorScreenPos();
        ImGui::Dummy(ImVec2(size, size));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 iconMax(iconPos.x + size, iconPos.y + size);
        dl->AddRectFilled(iconPos, iconMax,
            EditorTheme::ToCol32(ImVec4(tint.x, tint.y, tint.z, 0.18f)), 6.0f);
        dl->AddRect(iconPos, iconMax,
            EditorTheme::ToCol32(ImVec4(tint.x, tint.y, tint.z, 0.55f)), 6.0f, 0, 1.2f);
        const ImVec2 textSz = ImGui::CalcTextSize(text);
        dl->AddText(
            ImVec2(iconPos.x + (size - textSz.x) * 0.5f, iconPos.y + (size - textSz.y) * 0.5f),
            EditorTheme::ToCol32(ImVec4(0.95f, 0.96f, 0.98f, 1.0f)),
            text);
    }

}
