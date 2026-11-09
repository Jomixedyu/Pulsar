#pragma once
#include <Pulsar/Rendering/RenderGraph/Features/RenderFeatureSettings.h>
#include <Pulsar/Assets/Material.h>

namespace pulsar
{
    class FullScreenRenderFeatureSettings : public RenderFeatureSettings
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::FullScreenRenderFeatureSettings, RenderFeatureSettings);
    public:
        RenderFeatureFactory BuildRenderFeatureFactory() const override;
        void CollectObjectReferences(array_list<ObjectHandle>& references) const override;

        CORELIB_REFL_DECL_FIELD(m_material);
        ObjectPtr<Material> m_material;
    };
}
