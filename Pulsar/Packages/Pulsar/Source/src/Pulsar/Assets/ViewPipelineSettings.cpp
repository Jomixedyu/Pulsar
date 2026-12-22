#include "ViewPipelineSettings.h"
#include <CoreLib.Serialization/ReadWriteValue.h>
#include <CoreLib/Assembly.h>


namespace pulsar
{
    ViewPipelineSettings::ViewPipelineSettings()
    {
        init_sptr_member(m_features);
    }

    void ViewPipelineSettings::Serialize(SerializeContext& context)
    {
        auto node = context.Node;
        ser::Field(node, "Features", m_features);
    }

    void ViewPipelineSettings::CollectObjectReferences(array_list<ObjectHandle>& references) const
    {
        base::CollectObjectReferences(references);
        for (const auto& feature : *m_features)
        {
            if (feature)
                feature->CollectObjectReferences(references);
        }
    }

    void ViewPipelineSettings::PostEditChange(FieldInfo* info)
    {
        base::PostEditChange(info);
        NotifyModified();
    }

    void ViewPipelineSettings::GetSubscribeObserverHandles(array_list<ObjectHandle>& out)
    {
        base::GetSubscribeObserverHandles(out);
    }

    void ViewPipelineSettings::OnNotifyObserver(ObjectHandle inDependency, DependencyObjectState msg)
    {
        base::OnNotifyObserver(inDependency, msg);
        if (EnumHasFlag(msg, DependencyObjectState::Modified))
            NotifyModified();
    }

    void ViewPipelineSettings::NotifyModified()
    {
        RebuildObserver();
        RuntimeObjectManager::NotifyDependencySource(GetObjectHandle(), DependencyObjectState::Modified);
    }

    void ViewPipelineSettings::BuildRenderData(ViewPipelineRenderData& outData) const
    {
        outData.FeatureTypes.clear();
        outData.Features.clear();
        for (const auto& feature : *m_features)
        {
            if (!feature)
                continue;

            auto factory = feature->BuildRenderFeatureFactory();
            if (factory)
            {
                outData.FeatureTypes.push_back(feature->GetType());
                outData.Features.push_back(std::move(factory));
            }
        }
    }
}
