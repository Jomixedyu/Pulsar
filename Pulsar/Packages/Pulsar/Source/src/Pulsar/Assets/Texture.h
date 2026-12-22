#pragma once
#include <Pulsar/Asset.h>
#include <gfx/GFXTexture.h>

namespace pulsar
{
    CORELIB_DEF_ENUM(AssemblyObject_pulsar, pulsar,
        TextureCompressionFormat,
        ColorSRGBA_Compressed,
        MaskRGBA_Compressed,
        Alpha_Compressed,
        NormalMap_Compressed,
        HDR_Compressed,
        BitmapRGBA8,
        BitmapSRGBA8,
        BitmapRGBA16,
        BitmapRGBA32,
        BitmapR8,
        BitmapR16,
        BitmapR32
        );

    using SamplerFilter = gfx::GFXSamplerFilter;
    CORELIB_DEF_BOXING_ENUM_EXTERN(AssemblyObject_pulsar, pulsar, SamplerFilter, gfx::BuildEnumMap_SamplerFilter);
    using TextureFormat = gfx::GFXTextureFormat;
    using SamplerAddressMode = gfx::GFXSamplerAddressMode;
    CORELIB_DEF_BOXING_ENUM_EXTERN(AssemblyObject_pulsar, pulsar, SamplerAddressMode, gfx::BuildEnumMap_SamplerAddressMode);
    using SamplerConfig = gfx::GFXSamplerConfig;

}
CORELIB_DECL_BOXING(pulsar::TextureCompressionFormat, pulsar::BoxingTextureCompressionFormat);
CORELIB_DECL_BOXING(pulsar::SamplerFilter, pulsar::BoxingSamplerFilter);
CORELIB_DECL_BOXING(pulsar::SamplerAddressMode, pulsar::BoxingSamplerAddressMode);

namespace pulsar
{
    namespace rendering { class TextureProxy; }

    class Texture : public ObjectBase
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::Texture, ObjectBase);

    public:
        static hash_map<TextureCompressionFormat, gfx::GFXTextureFormat>* StaticGetFormatMapping(OSPlatform platform);
        void PostLoad() override;
        void OnDestroy() override;
        virtual bool UpdateRenderResource() = 0;
        virtual void ReleaseRenderResource() = 0;
        virtual bool IsRenderResourceCreated() const = 0;

        virtual int32_t GetWidth() const = 0;
        virtual int32_t GetHeight() const = 0;
        virtual Vector2i GetSize2di() const { return { this->GetWidth(), this->GetHeight() }; }
        virtual Vector2f GetSize2df() const { return Vector2f((float)this->GetWidth(), (float)this->GetHeight()); }
        virtual gfx::GFXTexturePtr GetGfxTexture() const { return nullptr; }
        // The render-thread proxy backing this texture; the GPU texture is created
        // asynchronously on the render thread, so resolve through the proxy.
        virtual std::shared_ptr<rendering::TextureProxy> GetTextureProxy() const { return nullptr; }
        virtual TextureCompressionFormat GetCompressedFormat() const { return TextureCompressionFormat::BitmapRGBA8; }
        virtual size_t GetOriginCompressedBinarySize() const { return 0; }
        virtual size_t GetRawBinarySize() const { return 0; }
        virtual size_t GetNativeBinarySize() const { return 0; }

        SamplerFilter GetSamplerFilter() const { return m_samplerFilter; }
        SamplerAddressMode GetSamplerAddressMode() const { return m_samplerAddressMode; }

    protected:
        CORELIB_REFL_DECL_FIELD(m_samplerAddressMode);
        SamplerAddressMode m_samplerAddressMode{};

        CORELIB_REFL_DECL_FIELD(m_samplerFilter);
        SamplerFilter m_samplerFilter = gfx::GFXSamplerFilter::Linear;
    };
    DECL_PTR(Texture);
}
