#include "Editor/Panels/OutputLogPanel.h"

#include <string>
#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Runtime/Core/Diagnostics/Log.h"

namespace Rvelent {

    void OutputLogPanel::OnDraw(EditorContext& /*ctx*/) {
        if (!m_Open) {
            return;
        }

        const auto& pal = EditorTheme::GetPalette();

        if (ImGui::Begin("Output Log", &m_Open)) {
            if (ImGui::Button("Clear")) {
                Log::ClearEntries();
            }
            ImGui::SameLine();
            ImGui::SetNextItemWidth(220.0f);
            ImGui::InputTextWithHint("##LogFilter", "Search log...", m_Filter, sizeof(m_Filter));

            ImGui::SameLine();
            const char* levelLabels[] = {"All Levels", "Info+", "Warnings+", "Errors Only"};
            ImGui::SetNextItemWidth(120.0f);
            ImGui::Combo("##LogLevel", &m_LevelFilter, levelLabels, IM_ARRAYSIZE(levelLabels));

            const auto entries = Log::GetEntriesSnapshot();
            auto matchesEntry = [&](const LogEntry& e) -> bool {
                if (!EditorTheme::ContainsCaseInsensitive(e.message, m_Filter)) {
                    return false;
                }
                if (m_LevelFilter == 1 && e.level < spdlog::level::info) return false;
                if (m_LevelFilter == 2 && e.level < spdlog::level::warn) return false;
                if (m_LevelFilter == 3 && e.level < spdlog::level::err) return false;
                return true;
            };

            ImGui::SameLine();
            if (ImGui::Button("Copy Visible")) {
                std::string allText;
                for (const auto& e : entries) {
                    if (matchesEntry(e)) {
                        allText += e.message;
                        allText += '\n';
                    }
                }
                ImGui::SetClipboardText(allText.c_str());
            }

            ImGui::Separator();

            ImGui::BeginChild("OutputLogScroll", ImVec2(0.0f, 0.0f), false, ImGuiWindowFlags_HorizontalScrollbar);
            int idx = 0;
            for (const auto& entry : entries) {
                if (!matchesEntry(entry)) {
                    continue;
                }
                ImVec4 color = pal.textPrimary;
                if (entry.level == spdlog::level::warn) {
                    color = pal.warningText;
                } else if (entry.level >= spdlog::level::err) {
                    color = ImVec4(0.96f, 0.42f, 0.42f, 1.0f);
                } else if (entry.level == spdlog::level::trace) {
                    color = pal.textMuted;
                }

                ImGui::PushID(idx++);
                ImGui::PushStyleColor(ImGuiCol_Text, color);
                ImGui::Selectable(entry.message.c_str(), false);
                ImGui::PopStyleColor();
                if (ImGui::BeginPopupContextItem("LogLineCtx")) {
                    if (ImGui::MenuItem("Copy Line")) {
                        ImGui::SetClipboardText(entry.message.c_str());
                    }
                    ImGui::EndPopup();
                }
                ImGui::PopID();
            }
            if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 8.0f) {
                ImGui::SetScrollHereY(1.0f);
            }
            ImGui::EndChild();
        }
        ImGui::End();
    }

}
