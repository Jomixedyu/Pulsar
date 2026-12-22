#pragma once
#include "CurveLinearColor.h"
#include "Texture2DBase.h"

namespace pulsar::rendering
{
    class TextureProxy;
}

namespace pulsar
{
    class CurveLinearColorAtlas : public Texture2DBase
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::CurveLinearColorAtlas, Texture2DBase);
        CORELIB_CLASS_ATTR(new CreateAssetAttribute);
    public:
        CurveLinearColorAtlas();
        void Serialize(SerializeContext& context) override;
        void PostLoad() override;
        void Generate();
        bool UpdateRenderResource() override;
        void ReleaseRenderResource() override;
        bool IsRenderResourceCreated() const override { return m_isCreatedGpuResource; }
        int32_t GetWidth() const override;
        int32_t GetHeight() const override;
        gfx::GFXTexturePtr GetGfxTexture() const override;
        std::shared_ptr<rendering::TextureProxy> GetTextureProxy() const override { return m_proxy; }

        void PostEditChange(FieldInfo* info) override;
        void OnNotifyObserver(ObjectHandle inDependency, DependencyObjectState msg) override;
        void GetSubscribeObserverHandles(array_list<ObjectHandle>& out) override;

        void CollectObjectReferences(array_list<ObjectHandle>& references) const override;
    protected:

        CORELIB_REFL_DECL_FIELD(m_width, new RangePropertyAttribute(4, 2048))
        int m_width;

        CORELIB_REFL_DECL_FIELD(m_height, new RangePropertyAttribute(4, 2048))
        int m_height;

        CORELIB_REFL_DECL_FIELD(m_colorCurveAssets, new ListItemAttribute(cltypeof<CurveLinearColor>()));
        List_sp<RCPtr<CurveLinearColor>> m_colorCurveAssets;

        bool m_isCreatedGpuResource = false;
        array_list<Color4b> m_bitmap;

        std::shared_ptr<rendering::TextureProxy> m_proxy;

    };
}
