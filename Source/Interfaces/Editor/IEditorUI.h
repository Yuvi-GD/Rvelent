#pragma once

#include <functional>
#include <string>
#include <string_view>

namespace Rvelent {

    /**
     * @brief Abstract Editor UI builder interface separating Editor panels and plugins
     *        from raw immediate-mode GUI calls and internal styling state.
     */
    class IEditorUI {
    public:
        virtual ~IEditorUI() = default;

        virtual bool BeginSection(const char* title, bool defaultOpen = true) = 0;
        virtual void EndSection() = 0;

        virtual bool BeginPropertyGrid(const char* id, float labelWidth = 132.0f) = 0;
        virtual void EndPropertyGrid() = 0;

        virtual bool PropertyText(const char* label, std::string& value, const char* hint = nullptr) = 0;
        virtual bool PropertyBool(const char* label, bool& value) = 0;
        virtual bool PropertyFloat(const char* label, float& value, float speed = 0.05f, float minVal = 0.0f, float maxVal = 0.0f) = 0;
        virtual bool PropertyInt(const char* label, int& value, int speed = 1, int minVal = 0, int maxVal = 0) = 0;
        virtual bool PropertyVec3(const char* label, float* xyz, float resetValue = 0.0f, float speed = 0.05f) = 0;
        virtual bool PropertyColor3(const char* label, float* rgb) = 0;
        virtual bool PropertyColor4(const char* label, float* rgba) = 0;

        virtual bool ActionButton(const char* label, float width = 0.0f) = 0;
        virtual bool PrimaryAddButton(const char* label = "+ Add", float width = 0.0f) = 0;
    };

}
