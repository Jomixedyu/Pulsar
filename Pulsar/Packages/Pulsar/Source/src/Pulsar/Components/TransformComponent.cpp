#include "Components/TransformComponent.h"

#include "TransformUtil.h"

#include <Pulsar/Node.h>
#include <Pulsar/Assets/NodeCollection.h>

namespace pulsar
{
    void TransformComponent::Serialize(SerializeContext& context)
    {
        base::Serialize(context);
        SerializeSceneObjectList(context.Node, "m_children", m_children);
    }
    ObjectPtr<TransformComponent> TransformComponent::FindByName(string_view name) const
    {
        for (auto& comp : *m_children)
        {
            if (!comp) continue;
            if (comp->GetNode()->GetName() == name)
                return comp;
            if (auto found = comp->FindByName(name))
                return found;
        }
        return nullptr;
    }

    ObjectPtr<TransformComponent> TransformComponent::FindByPath(string_view path) const
    {
        array_list<string> paths = StringUtil::Split(path, u8char('/'));

        auto target = self_ptr();
        for (size_t i = 0; i < paths.size(); ++i)
        {
            if (!target)
                return nullptr;

            target = target->FindByName(paths[i]);
            if (!target)
                return nullptr;
        }

        return target;
    }

    Vector3f TransformComponent::GetWorldPosition()
    {
        return GetParentLocalToWorldMatrix() * m_position;
    }
    void TransformComponent::SetWorldPosition(Vector3f value)
    {
        SetPosition(GetParentWorldToLocalMatrix() * value);
    }
    void TransformComponent::Translate(Vector3f value)
    {
        SetPosition(GetPosition() + value);
    }

    Vector3f TransformComponent::GetWorldScale()
    {
        auto mat = GetLocalToWorldMatrix();
        return Vector3f(
            jmath::Magnitude(mat[0].xyz()),
            jmath::Magnitude(mat[1].xyz()),
            jmath::Magnitude(mat[2].xyz())
        );
    }
    void TransformComponent::SetWorldScale(Vector3f value)
    {
        auto parentMat = GetParentLocalToWorldMatrix();
        Vector3f parentScale(
            jmath::Magnitude(parentMat[0].xyz()),
            jmath::Magnitude(parentMat[1].xyz()),
            jmath::Magnitude(parentMat[2].xyz())
        );
        SetScale(Vector3f(
            value.x / parentScale.x,
            value.y / parentScale.y,
            value.z / parentScale.z
        ));
    }
    Quat4f TransformComponent::GetWorldRotation()
    {
        if (m_parent)
        {
            return m_parent->GetWorldRotation() * m_rotation;
        }
        return m_rotation;
    }
    void TransformComponent::SetWorldRotation(Quat4f value)
    {
        if (m_parent)
        {
            SetRotation(jmath::Inverse(m_parent->GetWorldRotation()) * value);
        }
        else
        {
            SetRotation(value);
        }
    }
    void TransformComponent::SetRotation(Quat4f rotation)
    {
        m_rotation = rotation;
        m_isDirtyMatrix = true;
        m_euler = rotation.GetEuler(jmath::EulerOrder::YXZ);
        MakeTransformChanged();
    }

    Vector3f TransformComponent::GetEuler() const
    {
        auto euler = m_rotation.GetEuler(jmath::EulerOrder::YXZ);
        return {euler.x, euler.y, euler.z};
    }

    void TransformComponent::SetEuler(Vector3f value)
    {
        m_euler = value;
        m_rotation = Quat4f::FromEuler(value, jmath::EulerOrder::YXZ);
        MakeTransformChanged();
    }
    void TransformComponent::RotateEuler(Vector3f value)
    {
        RotateQuat(Quat4f::FromEuler(value));
    }
    void TransformComponent::RotateQuat(Quat4f quat)
    {
        m_rotation *= quat;
        m_euler = m_rotation.GetEuler(jmath::EulerOrder::YXZ);
        // m_rotation *= jmath::Inverse(quat) * quat * m_rotation;
        MakeTransformChanged();
    }
    void TransformComponent::TranslateRotateEuler(Vector3f pos, Vector3f euler)
    {
        Translate(pos);
        RotateEuler(euler);
    }
    Vector3f TransformComponent::GetForward()
    {
        Matrix4f mat = GetLocalToWorldMatrix();
        mat[3] = Vector4f{0, 0, 0, 1};
        return Normalize(mat * Vector3f{0, 0, 1});
    }
    Vector3f TransformComponent::GetUp()
    {
        Matrix4f mat = GetLocalToWorldMatrix();
        mat[3] = Vector4f{0, 0, 0, 1};
        return Normalize(mat * Vector3f{0, 1, 0});
    }
    Vector3f TransformComponent::GetRight()
    {
        Matrix4f mat = GetLocalToWorldMatrix();
        mat[3] = Vector4f{0, 0, 0, 1};
        auto right = Normalize( mat * Vector3f{1, 0, 0} );

        return right;
    }

    TransformComponent::TransformComponent()
        : m_localToWorldMatrix{1.f}, m_worldToLocalMatrix{1.f},
          m_scale(1.f, 1.f, 1.f)
    {
        m_children = mksptr(new List<ObjectPtr<TransformComponent>>);
    }
    void TransformComponent::BeginComponent()
    {
        base::BeginComponent();
    }

    static Matrix4f RootIdentMat{1};
    const Matrix4f& TransformComponent::GetParentLocalToWorldMatrix()
    {
        if (m_parent)
        {
            return m_parent->GetLocalToWorldMatrix();
        }
        else
        {
            return RootIdentMat;
        }
    }
    const Matrix4f& TransformComponent::GetParentWorldToLocalMatrix()
    {
        if (m_parent)
        {
            return m_parent->GetWorldToLocalMatrix();
        }
        else
        {
            return RootIdentMat;
        }
    }
    const Matrix4f& TransformComponent::GetLocalToWorldMatrix()
    {
        if (m_isDirtyMatrix)
            RebuildLocalToWorldMatrix();
        return m_localToWorldMatrix;
    }
    const Matrix4f& TransformComponent::GetWorldToLocalMatrix()
    {
        if (m_isDirtyMatrix)
            RebuildLocalToWorldMatrix();
        return m_worldToLocalMatrix;
    }
    void TransformComponent::OnTransformChanged()
    {
        base::OnTransformChanged();
        for (auto& childTransform : *this->m_children)
        {
            childTransform->MakeTransformChanged();
        }
    }

    void TransformComponent::RebuildLocalToWorldMatrix()
    {
        transutil::NewTRS(m_localToWorldMatrix, m_position, m_rotation, m_scale);
        if (m_parent)
        {
            m_localToWorldMatrix = m_parent->GetLocalToWorldMatrix() * m_localToWorldMatrix;
        }
        m_worldToLocalMatrix = Inverse(m_localToWorldMatrix);
        m_isDirtyMatrix = false;
    }
    void TransformComponent::PostEditChange(FieldInfo* info)
    {
        base::PostEditChange(info);
        auto& name = info->GetName();
        if (name == NAMEOF(m_position))
        {
            SetPosition(m_position);
        }
        else if (name == NAMEOF(m_euler))
        {
            SetEuler(m_euler);
        }
        else if (name == NAMEOF(m_rotation))
        {
            SetRotation(m_rotation);
            // refresh data on editor inspector
            m_euler = m_rotation.GetEuler();
        }
        else if (name == NAMEOF(m_scale))
        {
            SetScale(m_scale);
        }
    }

    void TransformComponent::MakeTransformChanged()
    {
        m_isDirtyMatrix = true;
        if (m_isBegun)
        {
            GetNode()->OnTransformChanged();
        }
    }

    bool TransformComponent::SetParent(ObjectPtr<TransformComponent> parent)
    {
        if (parent.IsMissing()) return false;
        if (m_parent == parent) return true;

        auto node = GetNode();
        auto* collection = node ? node->GetOwnerNodeCollection() : nullptr;
        if (parent)
        {
            auto parent_node = parent->GetNode();
            if (!node || !parent_node || parent_node->GetOwnerNodeCollection() != collection) return false;
            if (node->HasObjectFlags(OF_Destroying) || parent_node->HasObjectFlags(OF_Destroying)) return false;
            for (auto ancestor = parent; ancestor; ancestor = ancestor->GetParent())
                if (ancestor.GetPtr() == this) return false;
        }

        const bool destroying = !node || node->HasObjectFlags(OF_Destroying);
        const bool update_active = !destroying && node->IsBegun();
        const bool was_active = update_active && node->GetIsActive();
        if (m_parent) std::erase(*m_parent->m_children, self_ptr());
        else if (collection) collection->UnregisterRootNode(node);

        m_parent = parent;
        if (m_parent) m_parent->m_children->push_back(self_ptr());
        else if (collection && !destroying) collection->RegisterRootNode(node);

        if (update_active && was_active != node->GetIsActive()) node->OnParentActiveChanged();
        if (!destroying) MakeTransformChanged();
        return true;
    }
} // namespace pulsar
