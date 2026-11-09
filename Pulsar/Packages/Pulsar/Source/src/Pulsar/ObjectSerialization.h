#pragma once
#include <CoreLib.Serialization/Archive.h>
#include <Pulsar/ObjectBase.h>

namespace jxcorlib::ser
{
    class BlobManager;
}

namespace pulsar
{
    class SceneObject;
    class ObjectPtrBase;

    using SceneObjectTable = hash_map<guid_t, ObjectPtr<SceneObject>>;

    ObjectPtrBase ResolveAssetReference(guid_t guid);

    ser::Archive CreateObjectArchive(ser::ArchiveValue& root);
    ser::Archive CreateObjectArchive(const ser::ArchiveValue& root);

    ser::BlobManager* GetObjectBlobManager();
    bool ReadBlobData(const ser::ArchiveBlobHandle& handle, std::vector<uint8_t>& outData);
    bool WriteBlobData(guid_t assetId, const void* data, size_t size, ser::ArchiveBlobHandle& outHandle);

    class ObjectBlobManagerScope final
    {
    public:
        explicit ObjectBlobManagerScope(ser::BlobManager& manager);
        ~ObjectBlobManagerScope();

    private:
        ser::BlobManager* m_previous;
    };

    void ResolveSceneObjectReferences(Object& object, const SceneObjectTable& table, const guid_t& sourceCollectionGuid);
}
