#pragma once

#include "Editor/Panels/IEditorPanel.h"

namespace Rvelent {

    class DetailsPanel final : public IEditorPanel {
    public:
        std::string_view GetTitle() const override { return "Details"; }
        void OnDraw(EditorContext& ctx) override;
    };

}
