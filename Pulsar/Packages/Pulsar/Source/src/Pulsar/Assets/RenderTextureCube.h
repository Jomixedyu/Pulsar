#pragma once
#include "Texture.h"

namespace pulsar::rendering
{
    class TextureProxy;
}

namespace pulsar
{
    class RenderTextureCube : public Texture
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::RenderTextureCube, Texture);
        CORELIB_CLASS_ATTR(new CreateAssetAttribute);
    public:
        RenderTextureCube();
        bool UpdateRenderResource() override;
        void ReleaseRenderResource() override;
        bool IsRenderResourceCreated() const override;
        int32_t GetWidth() const override;
        int32_t GetHeight() const override;
        gfx::GFXTexturePtr GetGfxTexture() const override;

        void PostEditChange(FieldInfo* info) override;

    protected:
        void SetWidth(int32_t width);

    protected:
        CORELIB_REFL_DECL_FIELD(m_width);
        int32_t m_width;

        std::shared_ptr<rendering::TextureProxy> m_proxy;
        bool m_isCreated = false;
    };
} // namespace pulsar
