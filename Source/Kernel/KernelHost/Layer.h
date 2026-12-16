#pragma once

#include <string_view>

namespace Rvelent {

    class RvelentEngine;

    class Layer {
    public:
        explicit Layer(std::string_view name = "Layer") : m_Name(name) {}
        virtual ~Layer() = default;

        virtual void OnAttach(RvelentEngine& /*engine*/) {}
        virtual void OnDetach() {}
        virtual void OnUpdate(float /*deltaTime*/) {}
        virtual void OnRender() {}
        virtual void OnUIRender() {}
        virtual void OnRawEvent(const void* /*nativeEvent*/) {}

        std::string_view GetName() const { return m_Name; }

    private:
        std::string_view m_Name;
    };

}
