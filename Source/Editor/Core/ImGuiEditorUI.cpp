#include "Editor/Core/ImGuiEditorUI.h"

#include <cstdio>
#include <imgui.h>

#include "Editor/Components/PropertyGrid.h"
#include "Editor/Core/EditorWidgets.h"

namespace Rvelent {

    bool ImGuiEditorUI::BeginSection(const char* title, bool defaultOpen) {
        return EditorComponents::BeginCategorySection(title, defaultOpen);
    }

    void ImGuiEditorUI::EndSection() {
        // CollapsingHeader does not require an End call in ImGui
    }

    bool ImGuiEditorUI::BeginPropertyGrid(const char* id, float labelWidth) {
        return EditorComponents::BeginKeyValueTable(id, labelWidth);
    }

    void ImGuiEditorUI::EndPropertyGrid() {
        EditorComponents::EndKeyValueTable();
    }

    bool ImGuiEditorUI::PropertyText(const char* label, std::string& value, const char* hint) {
        ImGui::PushID(label);
        EditorComponents::KeyValueLabel(label);
        char buf[256]{};
        std::snprintf(buf, sizeof(buf), "%s", value.c_str());
        const bool changed = hint
            ? ImGui::InputTextWithHint("##Val", hint, buf, sizeof(buf))
            : ImGui::InputText("##Val", buf, sizeof(buf));
        if (changed) {
            value = buf;
        }
        ImGui::PopID();
        return changed;
    }

    bool ImGuiEditorUI::PropertyBool(const char* label, bool& value) {
        ImGui::PushID(label);
        EditorComponents::KeyValueLabel(label);
        const bool changed = ImGui::Checkbox("##Val", &value);
        ImGui::PopID();
        return changed;
    }

    bool ImGuiEditorUI::PropertyFloat(const char* label, float& value, float speed, float minVal, float maxVal) {
        ImGui::PushID(label);
        EditorComponents::KeyValueLabel(label);
        const bool changed = ImGui::DragFloat("##Val", &value, speed, minVal, maxVal, "%.2f");
        ImGui::PopID();
        return changed;
    }

    bool ImGuiEditorUI::PropertyInt(const char* label, int& value, int speed, int minVal, int maxVal) {
        ImGui::PushID(label);
        EditorComponents::KeyValueLabel(label);
        const bool changed = ImGui::DragInt("##Val", &value, static_cast<float>(speed), minVal, maxVal);
        ImGui::PopID();
        return changed;
    }

    bool ImGuiEditorUI::PropertyVec3(const char* label, float* xyz, float resetValue, float speed) {
        return EditorWidgets::PropertyVec3(label, xyz, resetValue, speed);
    }

    bool ImGuiEditorUI::PropertyColor3(const char* label, float* rgb) {
        ImGui::PushID(label);
        EditorComponents::KeyValueLabel(label);
        const bool changed = ImGui::ColorEdit3("##Val", rgb);
        ImGui::PopID();
        return changed;
    }

    bool ImGuiEditorUI::PropertyColor4(const char* label, float* rgba) {
        ImGui::PushID(label);
        EditorComponents::KeyValueLabel(label);
        const bool changed = ImGui::ColorEdit4("##Val", rgba);
        ImGui::PopID();
        return changed;
    }

    bool ImGuiEditorUI::ActionButton(const char* label, float width) {
        return ImGui::Button(label, ImVec2(width, 0.0f));
    }

    bool ImGuiEditorUI::PrimaryAddButton(const char* label, float width) {
        return EditorWidgets::GreenAddButton(label, ImVec2(width, 0.0f));
    }

}
