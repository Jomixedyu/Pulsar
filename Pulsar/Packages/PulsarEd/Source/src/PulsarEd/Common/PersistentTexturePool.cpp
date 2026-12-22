#include "Common/PersistentTexturePool.h"

#include <Pulsar/Rendering/TextureProxy.h>
#include <gfx/GFXTexture.h>
#include <algorithm>

namespace pulsared
{
    PersistentTexturePool::~PersistentTexturePool()
    {
        ClearCache();
    }

    void PersistentTexturePool::Register(const index_string& name, const pulsar::RCPtr<pulsar::Texture2D>& texture)
    {
        if (!texture)
            return;

        if (auto it = m_textures.find(name); it != m_textures.end() && it->second != texture)
            Unregister(name);

        m_textures.insert_or_assign(name, texture);
    }

    void PersistentTexturePool::Unregister(const index_string& name)
    {
        auto it = m_textures.find(name);
        if (it == m_textures.end())
            return;
        auto texture = it->second;
        m_textures.erase(it);
        if (texture && !texture->IsPersistent() &&
            std::ranges::none_of(m_textures, [&](const auto& entry) { return entry.second == texture; }))
            pulsar::DestroyObject(texture);
    }

    bool PersistentTexturePool::Contains(const index_string& name) const
    {
        return m_textures.find(name) != m_textures.end();
    }

    uint64_t PersistentTexturePool::GetTextureId(const index_string& name) const
    {
        auto it = m_textures.find(name);
        if (it == m_textures.end() || !it->second)
            return 0;
        auto proxy = it->second->GetTextureProxy();
        return proxy ? proxy->GetNativeViewHandle() : 0;
    }

    void PersistentTexturePool::ClearCache()
    {
        for (auto& [name, texture] : m_textures)
        {
            if (texture && !texture->IsPersistent()) pulsar::DestroyObject(texture);
        }
        m_textures.clear();
    }
} // namespace pulsared
