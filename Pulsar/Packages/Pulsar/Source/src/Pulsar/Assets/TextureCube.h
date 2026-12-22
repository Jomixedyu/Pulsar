#pragma once
#include <Pulsar/BulkData.h>
#include "Texture.h"

namespace pulsar::rendering
{
    class TextureProxy;
}


namespace pulsar
{
    class TextureCube : public Texture
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::TextureCube, Texture);

    public:
        bool UpdateRenderResource() override;
        void ReleaseRenderResource() override;
        bool IsRenderResourceCreated() const override { return m_isCreatedGPUResource; }
        gfx::GFXTexturePtr GetGfxTexture() const override;

    public:
        BulkDataPtr m_originData;

        std::shared_ptr<rendering::TextureProxy> m_proxy;

        bool m_isCreatedGPUResource{};

        int32_t m_width{};
    };
}
