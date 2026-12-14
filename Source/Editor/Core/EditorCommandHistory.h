#pragma once

#include <algorithm>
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

        void SetMaxHistory(size_t maxSteps) {
            m_MaxHistory = std::clamp<size_t>(maxSteps, 4, 512);
            while (m_UndoStack.size() > m_MaxHistory) {
                m_UndoStack.erase(m_UndoStack.begin());
            }
        }

        size_t GetMaxHistory() const { return m_MaxHistory; }

        void Push(EditorUndoEntry entry) {
            if (entry.beforeState == entry.afterState || !entry.applyState) {
                return;
            }
            m_UndoStack.push_back(std::move(entry));
            while (m_UndoStack.size() > m_MaxHistory) {
                m_UndoStack.erase(m_UndoStack.begin());
            }
            m_RedoStack.clear();
        }

        bool CanUndo() const { return !m_UndoStack.empty(); }
        bool CanRedo() const { return !m_RedoStack.empty(); }

        size_t GetUndoCount() const { return m_UndoStack.size(); }
        size_t GetRedoCount() const { return m_RedoStack.size(); }

        const std::vector<EditorUndoEntry>& GetUndoStack() const { return m_UndoStack; }
        const std::vector<EditorUndoEntry>& GetRedoStack() const { return m_RedoStack; }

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

        // targetCursor: 0 = initial state before undo[0], undoCount = current state, undoCount+redoCount = latest redoable state
        void JumpToStep(size_t targetCursor) {
            const size_t total = m_UndoStack.size() + m_RedoStack.size();
            targetCursor = std::min(targetCursor, total);
            while (m_UndoStack.size() > targetCursor && Undo()) {}
            while (m_UndoStack.size() < targetCursor && Redo()) {}
        }

    private:
        size_t m_MaxHistory = 64;
        std::vector<EditorUndoEntry> m_UndoStack;
        std::vector<EditorUndoEntry> m_RedoStack;
    };

}
