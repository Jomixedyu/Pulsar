#pragma once
#include <Pulsar/ObjectBase.h>
#include <Pulsar/ObjectSerialization.h>
#include <Pulsar/BulkDataManager.h>
#include <Pulsar/PersistentManager.h>
#include <map>

namespace pulsar
{
    class CreateAssetAttribute : public Attribute
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::CreateAssetAttribute, Attribute);
    public:
        CreateAssetAttribute() = default;
        explicit CreateAssetAttribute(const char* path) : m_instantiatePath(path) {}
        const char* GetInstantiatePath() const { return m_instantiatePath; }
    private:
        const char* m_instantiatePath = nullptr;
    };

    struct AssetObjectInfo
    {
        string Type;
        string Name;
    };

    struct AssetMetaData
    {
        guid_t Guid;
        AssetLocalId RootObject = 1;
        std::map<AssetLocalId, AssetObjectInfo> Objects;
        array_list<guid_t> Dependencies;
        array_list<string> Tags;

        const string& GetRootType() const { return Objects.at(RootObject).Type; }
        static SPtr<AssetMetaData> Read(ser::NodeAccessor node);
        void Write(ser::NodeAccessor node) const;
    };

    struct AssetObjectTable
    {
        hash_map<ObjectHandle, AssetLocalId> LocalIds;
        hash_map<AssetLocalId, ObjectHandle> Handles;

        void Add(AssetLocalId id, ObjectHandle handle);
        ObjectPtr<ObjectBase> Find(AssetLocalId id) const;
        AssetLocalId GetLocalId(ObjectHandle handle) const;
    };

    struct AssetSaveData
    {
        AssetMetaData Meta;
        ser::Value Data;
        AssetObjectTable Objects;
    };

    class Asset final
    {
    public:
        explicit Asset(guid_t guid, const ObjectPtr<ObjectBase>& root = {}) : m_guid(guid), m_rootObject(root) {}
        Asset(const Asset&) = delete;
        Asset& operator=(const Asset&) = delete;
        guid_t GetGuid() const { return m_guid; }
        ObjectPtr<ObjectBase> GetRootObject() const { return m_rootObject; }
        ObjectPtr<ObjectBase> FindObject(AssetLocalId id) const { return m_objects.Find(id); }
        AssetLocalId GetLocalId(ObjectHandle handle) const { return m_objects.GetLocalId(handle); }
        bool Serialize(AssetSaveData& output);
        void CommitSave(AssetObjectTable&& objects);
        bool CreateObjects(const AssetMetaData& meta, array_list<RCPtr<ObjectBase>>& created);
        bool DeserializeObjects(const ser::Value& data);
        ser::NodeAccessor FindRootObjectData(ser::NodeAccessor archive) const;
        BulkDataManager& GetBulkDataManager() { return m_bulkData; }
    private:
        BulkDataManager m_bulkData;
        guid_t m_guid;
        ObjectPtr<ObjectBase> m_rootObject;
        AssetObjectTable m_objects;
    };
}
