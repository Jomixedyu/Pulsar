#include "Components/VolumeComponent.h"
#include "Pulsar/Node.h"
#include "Pulsar/TransformUtil.h"
#include "Pulsar/Subsystems/PostProcessSubsystem.h"
#include "Pulsar/World.h"
#include "Pulsar/Gizmos.h"
#include "Pulsar/Rendering/SimplePrimitiveUtils.h"
#include <CoreLib.Math/Jmath.h>

namespace pulsar
{

    VolumeComponent::VolumeComponent()
    {
        m_canDrawGizmo = true;
    }

    void VolumeComponent::Serialize(SerializeContext& context)
    {
        base::Serialize(context);
        if (context.Node.IsWriting() && m_profile && !m_profile->IsPersistent())
            context.EmbeddedField("m_profile", m_profile);
        else
            ser::Field(context.Node, "m_profile", m_profile);
    }

    void VolumeComponent::CollectObjectReferences(array_list<ObjectHandle>& references) const
    {
        base::CollectObjectReferences(references);
        if (m_profile)
        {
            references.push_back(m_profile.GetHandle());
        }
    }

    void VolumeComponent::PostEditChange(FieldInfo* info)
    {
        base::PostEditChange(info);
        RebuildObserver();

        if (auto* world = GetWorld())
        {
            if (auto* ppSub = world->GetSubsystem<PostProcessSubsystem>())
                ppSub->NotifyVolumeSettingsChanged();
        }
    }

    void VolumeComponent::GetSubscribeObserverHandles(array_list<ObjectHandle>& out)
    {
        base::GetSubscribeObserverHandles(out);
        if (m_profile)
            out.push_back(m_profile.GetHandle());
    }

    void VolumeComponent::OnNotifyObserver(ObjectHandle inDependency, DependencyObjectState msg)
    {
        base::OnNotifyObserver(inDependency, msg);
        if (EnumHasFlag(msg, DependencyObjectState::Modified))
        {
            if (auto* world = GetWorld())
            {
                if (auto* ppSub = world->GetSubsystem<PostProcessSubsystem>())
                    ppSub->NotifyVolumeSettingsChanged();
            }
        }
    }

    void VolumeComponent::OnTransformChanged()
    {
        base::OnTransformChanged();
        if (auto* world = GetWorld())
        {
            if (auto* ppSub = world->GetSubsystem<PostProcessSubsystem>())
                ppSub->NotifyVolumeSettingsChanged();
        }
    }

    void VolumeComponent::OnDrawGizmo(GizmoPainter* painter, bool selected)
    {
        static auto boxArray = SimplePrimitiveUtils::CreateBox<Vector3f>();

        auto local2World = GetTransform()->GetLocalToWorldMatrix();
        auto extent = GetEffectiveExtent();
        auto color = selected ? GizmoPainter::DefaultSelectedLineColor : GizmoPainter::DefaultLineColor;

        StaticMeshVertex vertices[24];
        for (int i = 0; i < 24; ++i)
        {
            vertices[i].Position = local2World * (boxArray[i] * extent);
            vertices[i].Color = color;
        }
        painter->DrawLines(vertices, 24);

        // Draw blend distance outline (fainter, larger box)
        if (m_blendDistance > 0.0f && !m_isGlobal)
        {
            auto blendExtent = extent + Vector3f(m_blendDistance);
            StaticMeshVertex blendVerts[24];
            auto blendColor = Color4b{color.r, color.g, color.b, uint8_t(color.a * 0.4f)};
            for (int i = 0; i < 24; ++i)
            {
                blendVerts[i].Position = local2World * (boxArray[i] * blendExtent);
                blendVerts[i].Color = blendColor;
            }
            painter->DrawLines(blendVerts, 24);
        }
    }

    void VolumeComponent::BeginComponent()
    {
        base::BeginComponent();
        RebuildObserver();

        if (auto* world = GetWorld())
        {
            if (auto* ppSub = world->GetSubsystem<PostProcessSubsystem>())
                ppSub->RegisterVolume(this);
        }
    }

    void VolumeComponent::EndComponent()
    {
        if (auto* world = GetWorld())
        {
            if (auto* ppSub = world->GetSubsystem<PostProcessSubsystem>())
                ppSub->UnregisterVolume(this);
        }
        base::EndComponent();
    }

    void VolumeComponent::SetProfile(const RCPtr<VolumeProfile>& profile)
    {
        if (m_profile == profile)
            return;

        m_profile = profile;
        RebuildObserver();

        if (auto* world = GetWorld())
        {
            if (auto* ppSub = world->GetSubsystem<PostProcessSubsystem>())
                ppSub->NotifyVolumeSettingsChanged();
        }
    }

    Vector3f VolumeComponent::GetEffectiveExtent() const
    {
        auto node = GetNode();
        if (!node)
            return Vector3f(0.5f);

        auto transform = node->GetTransform();
        if (!transform)
            return Vector3f(0.5f);

        // Use the world scale as the box half-extent.
        return transform->GetWorldScale() * 0.5f;
    }

    float VolumeComponent::ComputeBlendWeight(const Vector3f& worldPos) const
    {
        if (m_isGlobal)
            return 1.0f;

        auto node = GetNode();
        if (!node)
            return 0.0f;

        auto transform = node->GetTransform();
        if (!transform)
            return 0.0f;

        // Transform world position into the volume's local space.
        Vector4f localPos4 = transform->GetWorldToLocalMatrix() * Vector4f(worldPos, 1.0f);
        Vector3f localPos = localPos4.xyz();

        Vector3f extent = GetEffectiveExtent();

        // Signed distance to box boundary (positive = outside).
        Vector3f d = jmath::Abs(localPos) - extent;
        float maxDist = jmath::MaxComponent(jmath::Max(d, Vector3f(0.0f)));

        // If fully inside, weight = 1.0.
        if (maxDist <= 0.0f)
            return 1.0f;

        // Hard cut if no blend distance.
        if (m_blendDistance <= 0.0f)
            return 0.0f;

        // Smooth blend from boundary outward.
        float t = maxDist / m_blendDistance;
        return std::max(0.0f, 1.0f - t);
    }

} // namespace pulsar
