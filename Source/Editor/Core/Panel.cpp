#include "Editor/Core/Panel.h"

#include <imgui.h>

namespace Rvelent {

    void Panel::Draw(EditorContext& ctx) {
        if (!m_Open) {
            return;
        }
        const bool customPadding = m_WindowPadding >= 0.0f;
        if (customPadding) {
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(m_WindowPadding, m_WindowPadding));
        }
        const bool visible = ImGui::Begin(m_Title.c_str(), m_Closable ? &m_Open : nullptr);
        if (customPadding) {
            ImGui::PopStyleVar();
        }
        if (visible) {
            OnDraw(ctx);
        } else {
            OnHidden(ctx);
        }
        ImGui::End();
    }

    void Panel::DrawContent(EditorContext& ctx) {
        if (m_Open) {
            OnDraw(ctx);
        }
    }

}
