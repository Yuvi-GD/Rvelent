#pragma once

#include "Editor/Panels/IEditorPanel.h"

namespace Rvelent {

    class OutputLogPanel final : public IEditorPanel {
    public:
        std::string_view GetTitle() const override { return "Output Log"; }
        void OnDraw(EditorContext& ctx) override;

    private:
        char m_Filter[128]{};
    };

}
