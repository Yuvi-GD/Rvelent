#pragma once

#include "Interfaces/Editor/IEditorPanel.h"

namespace Rvelent {

    class UndoHistoryPanel final : public IEditorPanel {
    public:
        UndoHistoryPanel() { m_Open = false; }

        std::string_view GetTitle() const override { return "Undo History"; }
        void OnDraw(EditorContext& ctx) override;
    };

}
