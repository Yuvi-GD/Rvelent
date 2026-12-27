#pragma once

#include <string>
#include <utility>

namespace Rvelent {

    struct EditorContext;

    /**
     * @brief Concrete base class for dockable editor panels.
     *        Owns open/close state and consistent ImGui window framing so panel
     *        implementations only draw their body content.
     */
    class Panel {
    public:
        explicit Panel(std::string title, bool openByDefault = true, bool closable = true, float windowPadding = -1.0f)
            : m_Title(std::move(title)), m_Open(openByDefault), m_Closable(closable), m_WindowPadding(windowPadding) {}
        virtual ~Panel() = default;

        const std::string& GetTitle() const { return m_Title; }
        bool IsOpen() const { return m_Open; }
        void SetOpen(bool open) { m_Open = open; }
        bool* OpenPtr() { return &m_Open; }
        bool IsClosable() const { return m_Closable; }

        /** Draws this panel as a dockable ImGui window. */
        void Draw(EditorContext& ctx);
        /** Draws only the panel body (for tab/layout hosting). */
        void DrawContent(EditorContext& ctx);

    protected:
        virtual void OnDraw(EditorContext& ctx) = 0;
        virtual void OnHidden(EditorContext& /*ctx*/) {}

    private:
        std::string m_Title;
        bool m_Open = true;
        bool m_Closable = true;
        float m_WindowPadding = -1.0f;
    };

}
