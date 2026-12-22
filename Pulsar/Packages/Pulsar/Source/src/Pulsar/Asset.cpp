#include "Asset.h"
#include "SceneObject.h"
#include <charconv>

namespace pulsar
{
    SPtr<AssetMetaData> AssetMetaData::Read(ser::NodeAccessor node)
    {
        auto meta = std::make_shared<AssetMetaData>();
        string guid;
        if (!node.Field("AssetGuid").TryRead(guid) || !guid_t::try_parse(guid, meta->Guid) || meta->Guid.is_empty() ||
            !node.Field("RootObject").TryRead(meta->RootObject) || !meta->RootObject) return {};
        auto objects = node.Field("Objects");
        if (!objects.PrepareObject()) return {};
        for (const auto& key : objects.GetFieldNames())
        {
            AssetLocalId id{};
            auto result = std::from_chars(key.data(), key.data() + key.size(), id);
            if (result.ec != std::errc{} || !id || key != std::to_string(id)) return {};
            auto entry = objects.Field(key);
            auto& info = meta->Objects[id];
            if (!entry.Field("Type").TryRead(info.Type) || info.Type.empty() || !entry.Field("Name").TryRead(info.Name)) return {};
        }
        if (!meta->Objects.contains(meta->RootObject)) return {};
        size_t count = 0;
        auto dependencies = node.Field("Dependencies");
        if (!dependencies.PrepareArray(count)) return {};
        for (size_t index = 0; index < count; ++index)
        {
            guid_t dependency;
            if (!dependencies.Element(index).TryRead(guid) || !guid_t::try_parse(guid, dependency) || dependency.is_empty()) return {};
            meta->Dependencies.push_back(dependency);
        }
        auto tags = node.Field("Tags");
        if (tags.IsValid())
        {
            if (!tags.PrepareArray(count)) return {};
            meta->Tags.resize(count);
            for (size_t index = 0; index < count; ++index)
                if (!tags.Element(index).TryRead(meta->Tags[index])) return {};
        }
        return meta;
    }

    void AssetMetaData::Write(ser::NodeAccessor node) const
    {
        node.PrepareObject();
        node.Field("AssetGuid").Write(Guid.to_string());
        node.Field("RootObject").Write(RootObject);
        auto objects = node.Field("Objects");
        objects.PrepareObject();
        for (const auto& [id, info] : Objects)
        {
            auto entry = objects.Field(std::to_string(id));
            entry.PrepareObject();
            entry.Field("Type").Write(info.Type);
            entry.Field("Name").Write(info.Name);
        }
        auto dependencies = node.Field("Dependencies");
        size_t count = Dependencies.size();
        dependencies.PrepareArray(count);
        for (size_t index = 0; index < count; ++index) dependencies.Element(index).Write(Dependencies[index].to_string());
        auto tags = node.Field("Tags");
        count = Tags.size();
        tags.PrepareArray(count);
        for (size_t index = 0; index < count; ++index) tags.Element(index).Write(Tags[index]);
    }

    void AssetObjectTable::Add(AssetLocalId id, ObjectHandle handle)
    {
        LocalIds.emplace(handle, id);
        Handles.emplace(id, handle);
    }

    ObjectPtr<ObjectBase> AssetObjectTable::Find(AssetLocalId id) const
    {
        auto found = Handles.find(id);
        return found == Handles.end() ? ObjectPtr<ObjectBase>{} : ObjectPtr<ObjectBase>::FromHandle(found->second);
    }

    AssetLocalId AssetObjectTable::GetLocalId(ObjectHandle handle) const
    {
        auto found = LocalIds.find(handle);
        return found == LocalIds.end() ? 0 : found->second;
    }

    void Asset::CommitSave(AssetObjectTable&& objects)
    {
        m_objects = std::move(objects);
    }

    ser::NodeAccessor Asset::FindRootObjectData(ser::NodeAccessor archive) const
    {
        AssetLocalId id{};
        if (!m_rootObject || !archive.IsReading() || !archive.Field("RootObject").TryRead(id) ||
            id != GetLocalId(m_rootObject.GetHandle())) return {};
        auto data = archive.Field("Objects").Field(std::to_string(id));
        return data.PrepareObject() ? data : ser::NodeAccessor{};
    }

    bool Asset::CreateObjects(const AssetMetaData& meta, array_list<RCPtr<ObjectBase>>& created)
    {
        if (meta.Guid != m_guid || m_rootObject || !m_objects.Handles.empty() || !meta.Objects.contains(meta.RootObject)) return false;
        for (const auto& [id, info] : meta.Objects)
        {
            auto* type = AssemblyManager::GlobalFindType(info.Type);
            if (!type || !id || (id == meta.RootObject && type->IsSubclassOf(cltypeof<SceneObject>()))) return false;
            auto object = NewObject(type);
            if (!object) return false;
            created.push_back(object);
            if (object->HasObjectFlags(OF_Transient)) return false;
            object->SetName(info.Name);
            m_objects.Add(id, object.GetHandle());
        }
        m_rootObject = FindObject(meta.RootObject);
        return true;
    }
}
