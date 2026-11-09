#pragma once
#include <Pulsar/Assembly.h>
#include <CoreLib/Object.h>
#include <CoreLib/Guid.h>
#include <Pulsar/Rendering/RenderGraph/Features/RenderFeature.h>
#include <functional>
#include <memory>

namespace pulsar
{
    struct ObjectHandle;
    using RenderFeatureFactory = std::function<std::unique_ptr<RenderFeature>()>;

    class RenderFeatureSettings : public Object
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::RenderFeatureSettings, Object);

    public:
        virtual RenderFeatureFactory BuildRenderFeatureFactory() const { return {}; }
        virtual void CollectObjectReferences(array_list<ObjectHandle>&) const {}
    };
}
