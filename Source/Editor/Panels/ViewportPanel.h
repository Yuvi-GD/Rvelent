#pragma once

#include "Interfaces/Editor/IEditorPanel.h"

namespace Rvelent {

    class ViewportPanel final : public IEditorPanel {
    public:
        std::string_view GetTitle() const override { return "Viewport"; }
        void OnDraw(EditorContext& ctx) override;
    };

}
