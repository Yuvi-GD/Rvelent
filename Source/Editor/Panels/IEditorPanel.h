#pragma once

#include <string_view>

namespace Rvelent {

    struct EditorContext;

    class IEditorPanel {
    public:
        virtual ~IEditorPanel() = default;

        virtual std::string_view GetTitle() const = 0;
        virtual void OnDraw(EditorContext& ctx) = 0;

        bool IsOpen() const { return m_Open; }
        void SetOpen(bool open) { m_Open = open; }
        bool* GetOpenPtr() { return &m_Open; }

    protected:
        bool m_Open = true;
    };

}
