#pragma once

#include <algorithm>
#include <imgui.h>

namespace Rvelent::EditorWidgets {

    inline bool GreenAddButton(const char* label = "+ Add", const ImVec2& size = ImVec2(0.0f, 0.0f)) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.11f, 0.46f, 0.25f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.16f, 0.58f, 0.33f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.09f, 0.38f, 0.20f, 1.0f));
        const bool clicked = ImGui::Button(label, size);
        ImGui::PopStyleColor(3);
        return clicked;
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

    inline bool PropertyVec3(const char* label, float* values, float resetValue = 0.0f, float speed = 0.05f) {
        bool changed = false;
        ImGui::PushID(label);
        PropertyLabel(label);

        const float avail = ImGui::GetContentRegionAvail().x;
        const float lineH = ImGui::GetFrameHeight();
        const float btnW = lineH * 0.85f;
        const float itemW = std::max(36.0f, (avail - btnW * 3.0f - 10.0f) / 3.0f);

        auto drawAxis = [&](const char* axis, float& val, ImVec4 col, ImVec4 colHover) {
            ImGui::PushStyleColor(ImGuiCol_Button, col);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, colHover);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, col);
            if (ImGui::Button(axis, ImVec2(btnW, lineH))) {
                val = resetValue;
                changed = true;
            }
            ImGui::PopStyleColor(3);
            ImGui::SameLine(0.0f, 2.0f);
            ImGui::SetNextItemWidth(itemW);
            ImGui::PushID(axis);
            if (ImGui::DragFloat("##v", &val, speed, 0.0f, 0.0f, "%.2f")) {
                changed = true;
            }
            ImGui::PopID();
        };

        drawAxis("X", values[0], ImVec4(0.72f, 0.18f, 0.18f, 1.0f), ImVec4(0.85f, 0.25f, 0.25f, 1.0f));
        ImGui::SameLine(0.0f, 4.0f);
        drawAxis("Y", values[1], ImVec4(0.18f, 0.60f, 0.22f, 1.0f), ImVec4(0.25f, 0.72f, 0.30f, 1.0f));
        ImGui::SameLine(0.0f, 4.0f);
        drawAxis("Z", values[2], ImVec4(0.16f, 0.44f, 0.80f, 1.0f), ImVec4(0.24f, 0.56f, 0.94f, 1.0f));

        ImGui::PopID();
        return changed;
    }

}
