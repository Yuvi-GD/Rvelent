#pragma once

#include "Editor/Core/Panel.h"

namespace Rvelent {

    class ViewportPanel final : public Panel {
    public:
        ViewportPanel() : Panel("Viewport", true, false, 0.0f) {}
        void OnDraw(EditorContext& ctx) override;
        void OnHidden(EditorContext& ctx) override;
    };

}
