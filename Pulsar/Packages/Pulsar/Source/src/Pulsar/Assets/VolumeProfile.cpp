#include "Pulsar/Assets/VolumeProfile.h"
#include <CoreLib.Serialization/ReadWriteArchiveValue.h>
#include <Pulsar/Logger.h>
#include <CoreLib/TypeHandle.h>

#include <CoreLib/Assembly.h>

#include <Pulsar/Assets/ColorGradingSettings.h>

namespace pulsar
{

    VolumeProfile::VolumeProfile()
    {
        init_sptr_member(m_effects);
    }

    void VolumeProfile::Serialize(ser::Archive& s)
    {
        base::Serialize(s);
        ser::ArchiveField(s, "Effects", m_effects);
    }

    void VolumeProfile::CollectObjectReferences(array_list<ObjectHandle>& references) const
    {
        base::CollectObjectReferences(references);
        for (auto& effect : *m_effects)
        {
            effect->CollectObjectReferences(references);
        }
    }

    void VolumeProfile::PostEditChange(FieldInfo* info)
    {
        base::PostEditChange(info);
        NotifyModified();
    }

    void VolumeProfile::GetSubscribeObserverHandles(array_list<ObjectHandle>& out)
    {
        base::GetSubscribeObserverHandles(out);
    }

    void VolumeProfile::OnNotifyObserver(ObjectHandle inDependency, DependencyObjectState msg)
    {
        base::OnNotifyObserver(inDependency, msg);
        if (EnumHasFlag(msg, DependencyObjectState::Modified))
            NotifyModified();
    }

    void VolumeProfile::NotifyModified()
    {
        RebuildObserver();
        RuntimeObjectManager::NotifyDependencySource(GetObjectHandle(), DependencyObjectState::Modified);
    }

} // namespace pulsar
