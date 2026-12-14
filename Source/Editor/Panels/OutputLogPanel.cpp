#include "Editor/Panels/OutputLogPanel.h"

#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Engine/Assets/AssetManager.h"

namespace Rvelent {

    void OutputLogPanel::OnDraw(EditorContext& ctx) {
        if (!m_Open) {
            return;
        }

        if (ImGui::Begin("Output Log", &m_Open)) {
            if (ImGui::Button("Clear")) {
                Log::ClearEntries();
            }
            ImGui::SameLine();
            ImGui::SetNextItemWidth(240.0f);
            ImGui::InputTextWithHint("##LogFilter", "Filter log...", m_Filter, sizeof(m_Filter));
            ImGui::SameLine();
            ImGui::TextDisabled("Active Level: %s  |  Indexed Assets: %zu",
                                VFS::ToVirtual(ctx.currentLevelPath).c_str(),
                                AssetManager::GetAllAssets().size());
            ImGui::Separator();

            ImGui::BeginChild("OutputLogScroll", ImVec2(0.0f, 0.0f), false, ImGuiWindowFlags_HorizontalScrollbar);
            const auto entries = Log::GetEntriesSnapshot();
            for (const auto& entry : entries) {
                if (!EditorTheme::ContainsCaseInsensitive(entry.message, m_Filter)) {
                    continue;
                }
                ImVec4 color(0.84f, 0.87f, 0.91f, 1.0f);
                if (entry.level == spdlog::level::warn) {
                    color = ImVec4(0.95f, 0.78f, 0.30f, 1.0f);
                } else if (entry.level >= spdlog::level::err) {
                    color = ImVec4(0.96f, 0.42f, 0.42f, 1.0f);
                } else if (entry.level == spdlog::level::trace) {
                    color = ImVec4(0.60f, 0.64f, 0.70f, 1.0f);
                }
                ImGui::PushStyleColor(ImGuiCol_Text, color);
                ImGui::TextUnformatted(entry.message.c_str());
                ImGui::PopStyleColor();
            }
            if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 8.0f) {
                ImGui::SetScrollHereY(1.0f);
            }
            ImGui::EndChild();
        }
        ImGui::End();
    }

}
