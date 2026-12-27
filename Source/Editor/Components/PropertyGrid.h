#pragma once

#include <imgui.h>

#include "Editor/Core/EditorTheme.h"

namespace Rvelent::EditorComponents {

    inline bool BeginCategorySection(const char* label, bool defaultOpen = true) {
        const auto& pal = EditorTheme::GetPalette();
        ImGui::PushStyleColor(ImGuiCol_Header, pal.sectionHeader);
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, pal.sectionHeaderHover);
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, pal.sectionHeaderActive);
        const ImGuiTreeNodeFlags flags = defaultOpen ? ImGuiTreeNodeFlags_DefaultOpen : ImGuiTreeNodeFlags_None;
        const bool opened = ImGui::CollapsingHeader(label, flags);
        ImGui::PopStyleColor(3);
        return opened;
    }

    inline bool BeginKeyValueTable(const char* id, float labelWidth = 148.0f) {
        if (!ImGui::BeginTable(id, 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_BordersInnerV)) {
            return false;
        }
        ImGui::TableSetupColumn("Property", ImGuiTableColumnFlags_WidthFixed, labelWidth);
        ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
        return true;
    }

    inline void KeyValueLabel(const char* label) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(label);
        ImGui::TableSetColumnIndex(1);
        ImGui::SetNextItemWidth(-1.0f);
    }

    inline void EndKeyValueTable() {
        ImGui::EndTable();
    }

    inline bool ResetValueButton(const char* id, bool show) {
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

}
