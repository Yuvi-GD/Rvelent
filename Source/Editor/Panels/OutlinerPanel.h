#pragma once

#include "Interfaces/Editor/IEditorPanel.h"
#include "Interfaces/Framework/IWorldService.h"

namespace Rvelent {

    class OutlinerPanel final : public IEditorPanel {
    public:
        std::string_view GetTitle() const override { return "Outliner"; }
        void OnDraw(EditorContext& ctx) override;

    private:
        void DrawEntityNode(EditorContext& ctx, EntityId entity, EntityId sceneRoot);

        char m_Filter[128]{};
        EntityId m_PendingDelete = kNullEntity;
    };

}
