#pragma once

#include "Editor/Core/Panel.h"

namespace Rvelent {

    class OutputLogPanel final : public Panel {
    public:
        OutputLogPanel() : Panel("Output Log") {}
        void OnDraw(EditorContext& ctx) override;

    private:
        char m_Filter[128]{};
        int m_LevelFilter = 0; // 0 = All, 1 = Info+, 2 = Warn+, 3 = Error+
    };

}
