#pragma once

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace Rvelent {

    struct EditorUndoEntry {
        std::string label;
        std::string beforeState;
        std::string afterState;
        std::function<void(const std::string&)> applyState;
    };

    class EditorCommandHistory {
    public:
        void Clear() {
            m_UndoStack.clear();
            m_RedoStack.clear();
        }

        void Push(EditorUndoEntry entry) {
            if (entry.beforeState == entry.afterState || !entry.applyState) {
                return;
            }
            m_UndoStack.push_back(std::move(entry));
            if (m_UndoStack.size() > kMaxHistory) {
                m_UndoStack.erase(m_UndoStack.begin());
            }
            m_RedoStack.clear();
        }

        bool CanUndo() const { return !m_UndoStack.empty(); }
        bool CanRedo() const { return !m_RedoStack.empty(); }

        std::string GetUndoLabel() const {
            return m_UndoStack.empty() ? std::string{} : m_UndoStack.back().label;
        }

        std::string GetRedoLabel() const {
            return m_RedoStack.empty() ? std::string{} : m_RedoStack.back().label;
        }

        bool Undo() {
            if (m_UndoStack.empty()) {
                return false;
            }
            auto entry = std::move(m_UndoStack.back());
            m_UndoStack.pop_back();
            entry.applyState(entry.beforeState);
            m_RedoStack.push_back(std::move(entry));
            return true;
        }

        bool Redo() {
            if (m_RedoStack.empty()) {
                return false;
            }
            auto entry = std::move(m_RedoStack.back());
            m_RedoStack.pop_back();
            entry.applyState(entry.afterState);
            m_UndoStack.push_back(std::move(entry));
            return true;
        }

    private:
        static constexpr size_t kMaxHistory = 64;
        std::vector<EditorUndoEntry> m_UndoStack;
        std::vector<EditorUndoEntry> m_RedoStack;
    };

}
