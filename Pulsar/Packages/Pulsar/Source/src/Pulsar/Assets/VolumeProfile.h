#pragma once
#include "Pulsar/Asset.h"
#include "Pulsar/Assets/VolumeSettings.h"
#include "Pulsar/Assets/TonemappingSettings.h"
#include "Pulsar/Assets/DisplayEncodingSettings.h"

namespace pulsar
{
    class VolumeProfile : public ObjectBase
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::VolumeProfile, ObjectBase);
        CORELIB_CLASS_ATTR(new CreateAssetAttribute);

    public:
        VolumeProfile();

    void Serialize(SerializeContext& context) override;
    void CollectObjectReferences(array_list<ObjectHandle>& references) const override;
    void PostEditChange(FieldInfo* info) override;
    void GetSubscribeObserverHandles(array_list<ObjectHandle>& out) override;
    void OnNotifyObserver(ObjectHandle inDependency, DependencyObjectState msg) override;
    void NotifyModified();

        const List_sp<SPtr<VolumeSettings>>& GetEffects() const { return m_effects; }
        List_sp<SPtr<VolumeSettings>>& GetEffects() { return m_effects; }

    protected:
        CORELIB_REFL_DECL_FIELD(m_effects, new ListItemAttribute(cltypeof<VolumeSettings>()));
        List_sp<SPtr<VolumeSettings>> m_effects;
    };

} // namespace pulsar
