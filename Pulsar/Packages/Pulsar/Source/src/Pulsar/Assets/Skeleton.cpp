#include "Assets/Skeleton.h"
#include "EngineMath.h"

namespace pulsar
{

    // -----------------------------------------------------------------------
    // Skeleton
    // -----------------------------------------------------------------------
    RCPtr<Skeleton> Skeleton::StaticCreate(string_view name, array_list<BoneInfo>&& bones, int32_t rootBoneIndex)
    {
        auto self = NewObject<Skeleton>();
        self->SetIndexName(name);
        self->m_bones = std::move(bones);
        self->m_rootBoneIndex = rootBoneIndex;
        return self;
    }

    int32_t Skeleton::FindBoneIndex(const string& name) const
    {
        for (int32_t i = 0; i < (int32_t)m_bones.size(); ++i)
        {
            if (m_bones[i].Name == name)
                return i;
        }
        return -1;
    }

    static void ReadWriteValue(ser::NodeAccessor s, BoneInfo& v)
    {
        ser::Field(s, "Name", v.Name);
        ser::Field(s, "Path", v.Path);
        ser::Field(s, "ParentIndex", v.ParentIndex);
        ser::Field(s, "LocalTranslation", v.LocalTranslation);
        ser::Field(s, "LocalRotation", v.LocalRotation);
        ser::Field(s, "LocalScale", v.LocalScale);
        ser::Field(s, "BindModelMatrix", v.BindModelMatrix);
        ser::Field(s, "InverseBindMatrix", v.InverseBindMatrix);
    }

    void Skeleton::Serialize(SerializeContext& context)
    {
        auto node = context.Node;
        ser::Field(node, "RootBoneIndex", m_rootBoneIndex);
        ser::Field(node, "Bones", m_bones);
    }

} // namespace pulsar
