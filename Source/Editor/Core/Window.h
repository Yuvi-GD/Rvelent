#pragma once

#include <functional>
#include <string>
#include <vector>

#include "Editor/Core/Panel.h"

namespace Rvelent {

    class RvelentEngine;
    struct EditorContext;

    /**
     * @brief One tab hosted by a Window's tab strip.
     *        A tab owns its draw callback, which may render a complete layout or
     *        draw directly into the tab body. Pinned tabs cannot be closed.
     */
    struct WindowTab {
        using DrawFn = std::function<void(EditorContext&)>;

        std::string id;
        std::string title;
        bool pinned = false;
        bool open = true;
        DrawFn drawContent;
    };

    /**
     * @brief Editor window container with clear ownership.
     *
     * A Window can act as:
     *  - an owned window frame (Begin/End) with borderless editor chrome helpers,
     *  - a window that owns a layout directly (SetLayout/DrawLayout),
     *  - a tab host / tab-only window or whole-tab main editor shell (DrawTabs),
     *  - a host for dockable Panel instances (RegisterPanel/DrawPanels),
     *  - a window drawing content directly (SetDirectDraw/DrawDirect).
     *
     * Platform window access stays an implementation detail; callers use this
     * header rather than the platform PlatformWindow contract for editor windows.
     */
    class Window {
    public:
        using DrawFn = std::function<void(EditorContext&)>;

        // Borderless editor chrome helpers (window controls, border, hit-testing).
        static float DrawControls(RvelentEngine* engine, float barHeight, float leftInteractiveWidth);
        static float DrawControls(EditorContext& ctx, float barHeight, float leftInteractiveWidth);
        static void DrawBorder(float thickness = 1.0f);

        // Owned ImGui window frame (standalone or modal window content).
        // Call End() unconditionally after Begin(), matching ImGui::Begin/End.
        bool Begin(const char* windowId, int windowFlags = 0, bool* pOpen = nullptr);
        void End();
        bool IsOpen() const { return m_OwnedOpen; }

        // Document tabs (tab host / tab-only window / main editor tab shell).
        void AddTab(WindowTab tab);
        void RemoveTab(const std::string& id);
        void OpenOrFocusTab(const std::string& id);
        void CloseTab(const std::string& id);
        bool IsTabOpen(const std::string& id) const;
        WindowTab* FindTab(const std::string& id);
        const std::vector<WindowTab>& GetTabs() const { return m_Tabs; }
        bool HasTabs() const { return !m_Tabs.empty(); }
        void DrawTabs(EditorContext& ctx, const DrawFn& drawEmptyFallback = nullptr);

        // Dockable panels owned by this window.
        void RegisterPanel(Panel* panel);
        void UnregisterPanel(Panel* panel);
        void ClearPanels();
        const std::vector<Panel*>& GetPanels() const { return m_Panels; }
        void DrawPanels(EditorContext& ctx);

        // Layout owned directly by this window (for example a dock layout).
        void SetLayout(DrawFn drawLayout);
        bool HasLayout() const { return static_cast<bool>(m_Layout); }
        void DrawLayout(EditorContext& ctx);

        // Content drawn directly into a window.
        void SetDirectDraw(DrawFn drawDirect);
        bool HasDirectDraw() const { return static_cast<bool>(m_DirectDraw); }
        void DrawDirect(EditorContext& ctx);
        void DrawDirect(EditorContext& ctx, const DrawFn& drawDirect);

        // Draws the owned content in order: layout, tabs, direct draw, panels.
        void DrawContent(EditorContext& ctx);

    private:
        std::vector<WindowTab> m_Tabs;
        std::string m_ActiveTabId;
        std::vector<Panel*> m_Panels;
        DrawFn m_Layout;
        DrawFn m_DirectDraw;
        bool m_OwnedOpen = false;
    };

}
