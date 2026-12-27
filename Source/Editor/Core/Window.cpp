#include "Editor/Core/Window.h"

#include <algorithm>
#include <utility>
#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Interfaces/Platform/IWindow.h"
#include "Kernel/KernelHost/RvelentEngine.h"

namespace Rvelent {

    float Window::DrawControls(RvelentEngine* engine, float barHeight, float leftInteractiveWidth) {
        constexpr float kBtnW = 42.0f;
        constexpr float kTotalW = kBtnW * 3.0f;
        if (!engine) {
            return kTotalW;
        }

        IWindow* window = engine->GetServices().TryGet<IWindow>();
        if (!window) {
            return kTotalW;
        }

        const float h = std::max(24.0f, barHeight);
        window->SetTitleBarHitTest(h, leftInteractiveWidth, kTotalW);

        const ImVec2 winPos = ImGui::GetWindowPos();
        const float winW = ImGui::GetWindowWidth();
        const float startX = winPos.x + winW - kTotalW;
        const float startY = winPos.y;
        const auto& pal = EditorTheme::GetPalette();
        ImDrawList* dl = ImGui::GetWindowDrawList();

        auto drawBtn = [&](int idx, const char* id, bool isClose) -> bool {
            const float bx = startX + static_cast<float>(idx) * kBtnW;
            ImGui::SetCursorScreenPos(ImVec2(bx, startY));
            const bool clicked = ImGui::InvisibleButton(id, ImVec2(kBtnW, h));
            const bool hovered = ImGui::IsItemHovered();
            const bool active = ImGui::IsItemActive();

            if (hovered || active) {
                ImVec4 bg = isClose
                    ? ImVec4(0.76f, 0.18f, 0.20f, active ? 1.0f : 0.92f)
                    : ImVec4(1.0f, 1.0f, 1.0f, active ? 0.14f : 0.08f);
                dl->AddRectFilled(ImVec2(bx, startY), ImVec2(bx + kBtnW, startY + h), EditorTheme::ToCol32(bg));
            }

            const ImU32 iconCol = EditorTheme::ToCol32((isClose && hovered) ? ImVec4(1, 1, 1, 1) : pal.textPrimary);
            const ImVec2 c(bx + kBtnW * 0.5f, startY + h * 0.5f);
            if (idx == 0) {
                dl->AddLine(ImVec2(c.x - 5.0f, c.y + 0.5f), ImVec2(c.x + 5.0f, c.y + 0.5f), iconCol, 1.3f);
            } else if (idx == 1) {
                if (window->IsMaximized()) {
                    dl->AddRect(ImVec2(c.x - 3.0f, c.y - 5.0f), ImVec2(c.x + 5.0f, c.y + 3.0f), iconCol, 0.0f, 0, 1.2f);
                    dl->AddRectFilled(ImVec2(c.x - 5.0f, c.y - 3.0f), ImVec2(c.x + 3.0f, c.y + 5.0f), EditorTheme::ToCol32(pal.windowBg));
                    dl->AddRect(ImVec2(c.x - 5.0f, c.y - 3.0f), ImVec2(c.x + 3.0f, c.y + 5.0f), iconCol, 0.0f, 0, 1.2f);
                } else {
                    dl->AddRect(ImVec2(c.x - 4.5f, c.y - 4.5f), ImVec2(c.x + 4.5f, c.y + 4.5f), iconCol, 0.0f, 0, 1.2f);
                }
            } else {
                dl->AddLine(ImVec2(c.x - 4.5f, c.y - 4.5f), ImVec2(c.x + 4.5f, c.y + 4.5f), iconCol, 1.4f);
                dl->AddLine(ImVec2(c.x + 4.5f, c.y - 4.5f), ImVec2(c.x - 4.5f, c.y + 4.5f), iconCol, 1.4f);
            }
            return clicked;
        };

        if (drawBtn(0, "##WinMin", false)) {
            window->Minimize();
        }
        if (drawBtn(1, "##WinMax", false)) {
            window->ToggleMaximize();
        }
        if (drawBtn(2, "##WinClose", true)) {
            engine->RequestExit();
        }
        return kTotalW;
    }

    float Window::DrawControls(EditorContext& ctx, float barHeight, float leftInteractiveWidth) {
        return DrawControls(ctx.engine, barHeight, leftInteractiveWidth);
    }

    void Window::DrawBorder(float thickness) {
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        if (!vp) {
            return;
        }
        const auto& pal = EditorTheme::GetPalette();
        ImDrawList* dl = ImGui::GetForegroundDrawList();
        dl->AddRect(vp->Pos, ImVec2(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y),
                    EditorTheme::ToCol32(pal.cardBorder), 0.0f, 0, thickness);
    }

    bool Window::Begin(const char* windowId, int windowFlags, bool* pOpen) {
        m_OwnedOpen = ImGui::Begin(windowId, pOpen, static_cast<ImGuiWindowFlags>(windowFlags));
        return m_OwnedOpen;
    }

    void Window::End() {
        ImGui::End();
        m_OwnedOpen = false;
    }

    void Window::AddTab(WindowTab tab) {
        for (auto& existing : m_Tabs) {
            if (existing.id == tab.id) {
                existing.title = std::move(tab.title);
                existing.pinned = tab.pinned;
                existing.open = true;
                if (tab.drawContent) {
                    existing.drawContent = std::move(tab.drawContent);
                }
                return;
            }
        }
        if (m_ActiveTabId.empty() && tab.open) {
            m_ActiveTabId = tab.id;
        }
        m_Tabs.push_back(std::move(tab));
    }

    void Window::RemoveTab(const std::string& id) {
        const auto it = std::remove_if(m_Tabs.begin(), m_Tabs.end(),
            [&](const WindowTab& tab) { return tab.id == id; });
        m_Tabs.erase(it, m_Tabs.end());
        if (m_ActiveTabId == id) {
            m_ActiveTabId.clear();
            for (const auto& tab : m_Tabs) {
                if (tab.open) {
                    m_ActiveTabId = tab.id;
                    break;
                }
            }
        }
    }

    void Window::OpenOrFocusTab(const std::string& id) {
        for (auto& tab : m_Tabs) {
            if (tab.id == id) {
                tab.open = true;
                m_ActiveTabId = id;
                return;
            }
        }
    }

    void Window::CloseTab(const std::string& id) {
        for (auto& tab : m_Tabs) {
            if (tab.id != id) {
                continue;
            }
            if (tab.pinned) {
                return;
            }
            tab.open = false;
            if (m_ActiveTabId == id) {
                m_ActiveTabId.clear();
                for (const auto& candidate : m_Tabs) {
                    if (candidate.open) {
                        m_ActiveTabId = candidate.id;
                        break;
                    }
                }
            }
            return;
        }
    }

    bool Window::IsTabOpen(const std::string& id) const {
        for (const auto& tab : m_Tabs) {
            if (tab.id == id) {
                return tab.open;
            }
        }
        return false;
    }

    WindowTab* Window::FindTab(const std::string& id) {
        for (auto& tab : m_Tabs) {
            if (tab.id == id) {
                return &tab;
            }
        }
        return nullptr;
    }

    void Window::DrawTabs(EditorContext& ctx, const DrawFn& drawEmptyFallback) {
        const bool anyOpen = std::any_of(m_Tabs.begin(), m_Tabs.end(),
            [](const WindowTab& tab) { return tab.open; });
        if (!anyOpen) {
            if (drawEmptyFallback) {
                drawEmptyFallback(ctx);
            }
            return;
        }

        if (ImGui::BeginTabBar("##WindowDocumentTabs", ImGuiTabBarFlags_Reorderable | ImGuiTabBarFlags_FittingPolicyScroll)) {
            ImGui::PushID(this);
            for (auto& tab : m_Tabs) {
                if (!tab.open) {
                    continue;
                }
                bool* pOpen = tab.pinned ? nullptr : &tab.open;
                const ImGuiTabItemFlags flags = (m_ActiveTabId == tab.id) ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None;
                const std::string label = tab.title + "###" + tab.id;
                if (ImGui::BeginTabItem(label.c_str(), pOpen, flags)) {
                    m_ActiveTabId = tab.id;
                    if (tab.drawContent) {
                        tab.drawContent(ctx);
                    }
                    ImGui::EndTabItem();
                }
            }
            ImGui::PopID();
            ImGui::EndTabBar();
        }

        const WindowTab* active = FindTab(m_ActiveTabId);
        if (!active || !active->open) {
            m_ActiveTabId.clear();
            for (const auto& tab : m_Tabs) {
                if (tab.open) {
                    m_ActiveTabId = tab.id;
                    break;
                }
            }
        }
    }

    void Window::RegisterPanel(Panel* panel) {
        if (!panel) {
            return;
        }
        if (std::find(m_Panels.begin(), m_Panels.end(), panel) == m_Panels.end()) {
            m_Panels.push_back(panel);
        }
    }

    void Window::UnregisterPanel(Panel* panel) {
        m_Panels.erase(std::remove(m_Panels.begin(), m_Panels.end(), panel), m_Panels.end());
    }

    void Window::ClearPanels() {
        m_Panels.clear();
    }

    void Window::DrawPanels(EditorContext& ctx) {
        for (Panel* panel : m_Panels) {
            if (panel && panel->IsOpen()) {
                panel->Draw(ctx);
            }
        }
    }

    void Window::SetLayout(DrawFn drawLayout) {
        m_Layout = std::move(drawLayout);
    }

    void Window::DrawLayout(EditorContext& ctx) {
        if (m_Layout) {
            m_Layout(ctx);
        }
    }

    void Window::SetDirectDraw(DrawFn drawDirect) {
        m_DirectDraw = std::move(drawDirect);
    }

    void Window::DrawDirect(EditorContext& ctx) {
        if (m_DirectDraw) {
            m_DirectDraw(ctx);
        }
    }

    void Window::DrawDirect(EditorContext& ctx, const DrawFn& drawDirect) {
        if (drawDirect) {
            drawDirect(ctx);
        }
    }

    void Window::DrawContent(EditorContext& ctx) {
        DrawLayout(ctx);
        DrawTabs(ctx);
        DrawDirect(ctx);
        DrawPanels(ctx);
    }

}
