#include "ObjectSerialization.h"
#include "Application.h"
#include "AssetObject.h"
#include "SceneObject.h"

#include <CoreLib.Serialization/BlobManager.h>
#include <CoreLib/Reflection.h>

#include <cassert>
#include <unordered_set>

namespace pulsar
{
    namespace
    {
        thread_local ser::BlobManager* g_objectBlobManager = nullptr;

        bool ResolveSceneObjectValue(const SPtr<Object>& value, const SceneObjectTable& table,
            const guid_t& sourceCollectionGuid, std::unordered_set<const Object*>& visited)
        {
            if (!value) return false;

            if (auto* scenePtr = dynamic_cast<BoxingSceneObjectPtrBase*>(value.get()))
            {
                if (scenePtr->ptr.CollectionGuid != sourceCollectionGuid)
                    return false;
                if (!scenePtr->ptr.SceneObjectGuid.is_empty())
                {
                    if (auto it = table.find(scenePtr->ptr.SceneObjectGuid); it != table.end() && it->second)
                    {
                        scenePtr->ptr = SceneObjectPtrBase::UnsafeCreate(it->second.GetHandle());
                        return true;
                    }
                }
                return false;
            }

            if (auto* list = dynamic_cast<IList*>(value.get()))
            {
                const int32_t count = list->GetCount();
                for (int32_t i = 0; i < count; ++i)
                {
                    auto element = list->At(i);
                    if (ResolveSceneObjectValue(element, table, sourceCollectionGuid, visited))
                        list->SetAt(i, element);
                }
                return false;
            }

            if (value->GetType()->IsPrimitiveType() || value->GetType()->IsEnum() ||
                value->GetType()->IsImplementedInterface(cltypeof<IStringify>()))
                return false;
            if (!visited.insert(value.get()).second) return false;

            array_list<FieldInfo*> fields;
            value->GetType()->GetFieldInfos(fields, TypeBinding::NonPublic);
            for (FieldInfo* field : fields)
            {
                if (field->IsDefinedAttribute(cltypeof<NoSerializableAttribtue>()))
                    continue;
                auto fieldValue = field->GetValue(value.get());
                if (ResolveSceneObjectValue(fieldValue, table, sourceCollectionGuid, visited))
                    field->SetValue(value.get(), fieldValue);
            }
            return false;
        }
    }

    ObjectPtrBase ResolveAssetReference(guid_t guid)
    {
        return RuntimeAssetManager::GetLoadedAssetByGuid(guid);
    }

    ser::Archive CreateObjectArchive(ser::ArchiveValue& root)
    {
        return ser::Archive::CreateWriter(root);
    }

    ser::Archive CreateObjectArchive(const ser::ArchiveValue& root)
    {
        return ser::Archive::CreateReader(root);
    }

    ser::BlobManager* GetObjectBlobManager()
    {
        if (g_objectBlobManager) return g_objectBlobManager;
        return Application::inst() ? Application::inst()->GetBlobManager() : nullptr;
    }

    bool ReadBlobData(const ser::ArchiveBlobHandle& handle, std::vector<uint8_t>& outData)
    {
        if (handle.IsEmpty()) return false;
        auto* manager = GetObjectBlobManager();
        const bool result = manager && manager->Read(handle, outData);
        assert(result && "Failed to read required asset blob");
        return result;
    }

    bool WriteBlobData(guid_t assetId, const void* data, size_t size, ser::ArchiveBlobHandle& outHandle)
    {
        auto* manager = GetObjectBlobManager();
        if (!manager || assetId.is_empty())
        {
            return false;
        }
        outHandle.Id = assetId;
        return manager->Write(data, size, outHandle);
    }

    ObjectBlobManagerScope::ObjectBlobManagerScope(ser::BlobManager& manager)
        : m_previous(g_objectBlobManager)
    {
        g_objectBlobManager = &manager;
    }

    ObjectBlobManagerScope::~ObjectBlobManagerScope()
    {
        g_objectBlobManager = m_previous;
    }

    void ResolveSceneObjectReferences(Object& object, const SceneObjectTable& table, const guid_t& sourceCollectionGuid)
    {
        std::unordered_set<const Object*> visited;
        array_list<FieldInfo*> fields;
        object.GetType()->GetFieldInfos(fields, TypeBinding::NonPublic);
        for (FieldInfo* field : fields)
        {
            if (field->IsDefinedAttribute(cltypeof<NoSerializableAttribtue>()))
                continue;
            auto fieldValue = field->GetValue(&object);
            if (ResolveSceneObjectValue(fieldValue, table, sourceCollectionGuid, visited))
                field->SetValue(&object, fieldValue);
        }
    }
}
