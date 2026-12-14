#include "Runtime/Engine/Core/ServiceRegistry.h"

#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Core/Hash/Hash.h"

namespace Rvelent {

    void ServiceRegistry::RegisterInternal(uint64_t id, std::string name, void* rawPtr, std::shared_ptr<void> owned) {
        if (const auto it = m_IndexById.find(id); it != m_IndexById.end()) {
            m_Entries[it->second].owned = std::move(owned);
            m_Entries[it->second].rawPtr = rawPtr;
            m_Entries[it->second].name = std::move(name);
            return;
        }
        m_IndexById[id] = m_Entries.size();
        m_Entries.push_back(Entry{
            .id = id,
            .name = std::move(name),
            .rawPtr = rawPtr,
            .owned = std::move(owned)
        });
    }

    void* ServiceRegistry::TryGetRaw(uint64_t id) const {
        if (const auto it = m_IndexById.find(id); it != m_IndexById.end()) {
            return m_Entries[it->second].rawPtr;
        }
        return nullptr;
    }

    bool ServiceRegistry::HasByName(std::string_view interfaceName) const {
        return TryGetRaw(Hash::String(interfaceName)) != nullptr;
    }

    void ServiceRegistry::UnregisterById(uint64_t id) {
        const auto it = m_IndexById.find(id);
        if (it == m_IndexById.end()) {
            return;
        }
        const size_t idx = it->second;
        m_IndexById.erase(it);
        m_Entries.erase(m_Entries.begin() + static_cast<ptrdiff_t>(idx));
        for (size_t i = idx; i < m_Entries.size(); ++i) {
            m_IndexById[m_Entries[i].id] = i;
        }
    }

    std::vector<std::string_view> ServiceRegistry::GetRegisteredNames() const {
        std::vector<std::string_view> names;
        names.reserve(m_Entries.size());
        for (const auto& e : m_Entries) {
            names.push_back(e.name);
        }
        return names;
    }

    void ServiceRegistry::Clear() {
        while (!m_Entries.empty()) {
            m_IndexById.erase(m_Entries.back().id);
            m_Entries.pop_back();
        }
    }

}
