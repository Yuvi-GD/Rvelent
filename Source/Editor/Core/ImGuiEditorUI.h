#pragma once

#include "Editor/Interfaces/IEditorUI.h"

namespace Rvelent {

    class ImGuiEditorUI final : public IEditorUI {
    public:
        bool BeginSection(const char* title, bool defaultOpen = true) override;
        void EndSection() override;

        bool BeginPropertyGrid(const char* id, float labelWidth = 132.0f) override;
        void EndPropertyGrid() override;

        bool PropertyText(const char* label, std::string& value, const char* hint = nullptr) override;
        bool PropertyBool(const char* label, bool& value) override;
        bool PropertyFloat(const char* label, float& value, float speed = 0.05f, float minVal = 0.0f, float maxVal = 0.0f) override;
        bool PropertyInt(const char* label, int& value, int speed = 1, int minVal = 0, int maxVal = 0) override;
        bool PropertyVec3(const char* label, float* xyz, float resetValue = 0.0f, float speed = 0.05f) override;
        bool PropertyColor3(const char* label, float* rgb) override;
        bool PropertyColor4(const char* label, float* rgba) override;

        bool ActionButton(const char* label, float width = 0.0f) override;
        bool PrimaryAddButton(const char* label = "+ Add", float width = 0.0f) override;
    };

}
