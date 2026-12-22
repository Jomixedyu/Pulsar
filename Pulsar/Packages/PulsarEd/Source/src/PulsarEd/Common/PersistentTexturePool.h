#pragma once
#include <Pulsar/Assets/Texture2D.h>
#include <CoreLib/index_string.hpp>
#include <cstdint>
#include <unordered_map>

namespace pulsared
{
    class PersistentTexturePool final
    {
    public:
        PersistentTexturePool() = default;
        ~PersistentTexturePool();

        void Register(const index_string& name, const pulsar::RCPtr<pulsar::Texture2D>& texture);

        void Unregister(const index_string& name);

        // True when the name is registered (its texture may still be creating).
        bool Contains(const index_string& name) const;

        // Main thread only. 0 = not ready yet.
        uint64_t GetTextureId(const index_string& name) const;

        void ClearCache();

    private:
        std::unordered_map<index_string, pulsar::RCPtr<pulsar::Texture2D>> m_textures;
    };
}
