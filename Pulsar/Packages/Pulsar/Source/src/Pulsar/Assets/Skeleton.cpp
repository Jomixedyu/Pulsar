#include "Assets/Skeleton.h"
#include "EngineMath.h"

namespace pulsar
{

    // -----------------------------------------------------------------------
    // Skeleton
    // -----------------------------------------------------------------------
    ObjectPtr<Skeleton> Skeleton::StaticCreate(string_view name, array_list<BoneInfo>&& bones, int32_t rootBoneIndex)
    {
        auto self = NewAssetObject<Skeleton>();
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

    static void ReadWriteArchiveValue(ser::Archive s, BoneInfo& v)
    {
        ser::ArchiveField(s, "Name", v.Name);
        ser::ArchiveField(s, "Path", v.Path);
        ser::ArchiveField(s, "ParentIndex", v.ParentIndex);
        ser::ArchiveField(s, "LocalTranslation", v.LocalTranslation);
        ser::ArchiveField(s, "LocalRotation", v.LocalRotation);
        ser::ArchiveField(s, "LocalScale", v.LocalScale);
        ser::ArchiveField(s, "BindModelMatrix", v.BindModelMatrix);
        ser::ArchiveField(s, "InverseBindMatrix", v.InverseBindMatrix);
    }

    void Skeleton::Serialize(ser::Archive& s)
    {
        base::Serialize(s);
        ser::ArchiveField(s, "RootBoneIndex", m_rootBoneIndex);
        ser::ArchiveField(s, "Bones", m_bones);
    }

} // namespace pulsar
