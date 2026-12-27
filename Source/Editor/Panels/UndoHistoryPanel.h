#pragma once

#include "Editor/Core/Panel.h"

namespace Rvelent {

    class UndoHistoryPanel final : public Panel {
    public:
        UndoHistoryPanel() : Panel("Undo History", false) {}
        void OnDraw(EditorContext& ctx) override;
    };

}
