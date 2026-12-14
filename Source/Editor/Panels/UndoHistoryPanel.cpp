#include "Editor/Panels/UndoHistoryPanel.h"

#include <cstdio>
#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"

namespace Rvelent {

    void UndoHistoryPanel::OnDraw(EditorContext& ctx) {
        if (!m_Open) {
            return;
        }

        const auto& pal = EditorTheme::GetPalette();

        if (ImGui::Begin("Undo History", &m_Open)) {
            auto& history = ctx.commandHistory;
            const size_t undoCount = history.GetUndoCount();
            const size_t redoCount = history.GetRedoCount();

            ImGui::TextDisabled("Steps: %zu / %zu   |   Redoable: %zu",
                                undoCount, history.GetMaxHistory(), redoCount);
            ImGui::SameLine();
            const float rightX = ImGui::GetWindowContentRegionMax().x - 68.0f;
            if (rightX > ImGui::GetCursorPosX() + 12.0f) {
                ImGui::SetCursorPosX(rightX);
            }
            if (ImGui::SmallButton("Clear")) {
                history.Clear();
            }
            ImGui::Separator();

            if (ImGui::BeginChild("UndoHistoryList", ImVec2(0.0f, 0.0f))) {
                const bool atInitial = (undoCount == 0);
                if (ImGui::Selectable("[0]  Initial State", atInitial)) {
                    history.JumpToStep(0);
                }

                const auto& undoStack = history.GetUndoStack();
                for (size_t i = 0; i < undoStack.size(); ++i) {
                    const size_t cursorIdx = i + 1;
                    const bool isCurrent = (cursorIdx == undoCount);
                    char rowLabel[192]{};
                    std::snprintf(rowLabel, sizeof(rowLabel), "[%zu]  %s", cursorIdx, undoStack[i].label.c_str());
                    if (ImGui::Selectable(rowLabel, isCurrent)) {
                        history.JumpToStep(cursorIdx);
                    }
                }

                const auto& redoStack = history.GetRedoStack();
                for (size_t r = 0; r < redoStack.size(); ++r) {
                    const size_t stackIdx = redoStack.size() - 1 - r;
                    const size_t cursorIdx = undoCount + r + 1;
                    char rowLabel[192]{};
                    std::snprintf(rowLabel, sizeof(rowLabel), "[%zu]  %s  (Redo)", cursorIdx, redoStack[stackIdx].label.c_str());
                    ImGui::PushStyleColor(ImGuiCol_Text, pal.textMuted);
                    if (ImGui::Selectable(rowLabel, false)) {
                        history.JumpToStep(cursorIdx);
                    }
                    ImGui::PopStyleColor();
                }
            }
            ImGui::EndChild();
        }
        ImGui::End();
    }

}
