#pragma once

#include "Interfaces/Editor/IEditorPanel.h"

namespace Rvelent {

    class OutputLogPanel final : public IEditorPanel {
    public:
        std::string_view GetTitle() const override { return "Output Log"; }
        void OnDraw(EditorContext& ctx) override;

    private:
        char m_Filter[128]{};
        int m_LevelFilter = 0; // 0 = All, 1 = Info+, 2 = Warn+, 3 = Error+
    };

}
