#include <CoreLib/Guid.h>
#include "ObjectBase.h"
#include "ObjectSerialization.h"
#include "Asset.h"
#include "PersistentManager.h"
#include "Logger.h"
#include <CoreLib.Serialization/ReadWriteValue.h>
#include <CoreLib/Reflection.h>
#include <map>
#include <ranges>
#include <stdexcept>

namespace pulsar
{

    namespace
    {
        void CollectReferenceValue(const SPtr<Object>& value, array_list<ObjectHandle>& references,
            std::unordered_set<const Object*>& visited, array_list<SPtr<Object>>& visitedObjects)
        {
            if (!value) return;

            if (auto* handle = dynamic_cast<BoxingObjectHandle*>(value.get()))
            {
                if (handle->GetHandle()) references.push_back(handle->GetHandle());
                return;
            }
            if (auto* pointer = dynamic_cast<PointerBoxingObject*>(value.get()))
            {
                if (auto* object = dynamic_cast<ObjectBase*>(pointer->GetPointer()))
                    if (object->GetObjectHandle()) references.push_back(object->GetObjectHandle());
                return;
            }
            if (value->GetType()->IsPrimitiveType() || value->GetType()->IsEnum()) return;
            if (!visited.insert(value.get()).second) return;
            visitedObjects.push_back(value);

            if (auto* list = dynamic_cast<IList*>(value.get()))
            {
                for (int32_t index = 0; index < list->GetCount(); ++index)
                    CollectReferenceValue(list->At(index), references, visited, visitedObjects);
                return;
            }

            for (FieldInfo* field : value->GetType()->GetFieldInfos(TypeBinding::NonPublic))
                CollectReferenceValue(field->GetValue(value.get()), references, visited, visitedObjects);
        }

        struct RuntimeObjectPointerValue
        {
            ObjectHandle Handle{};
            SPtr<ObjectBase> OriginalObject;
            [[not_null]] SPtr<ManagedPointer> ManagedPtr;

            [[always_inline]] bool IsValid() const
            {
                return OriginalObject != nullptr;
            }
        };

        struct ObjectManager
        {
            hash_map<ObjectHandle, RuntimeObjectPointerValue> Map;

            RuntimeObjectPointerValue* Get(const ObjectHandle& handle)
            {
                auto it = Map.find(handle);
                if (it != Map.end())
                {
                    return &it->second;
                }
                return nullptr;
            }

            void Remove(const ObjectHandle& handle)
            {
                auto it = Map.find(handle);
                if (it == Map.end())
                    return;

                auto& value = it->second;

                auto object = std::move(value.OriginalObject);
                value.ManagedPtr->SetEmptyPtr();

                Map.erase(it);
            }

        };
    }


    // using _object_table_t = hash_map<ObjectHandle, RuntimeObjectPointerValue>;
    // static auto& _object_table()
    // {
    //     static _object_table_t table;
    //     return table;
    // }

    static ObjectManager& GetObjectManager()
    {
        static ObjectManager Mgr;
        return Mgr;
    }

    static auto& _depends()
    {
        static hash_map<ObjectHandle, array_list<ObjectHandle>> map;
        return map;
    }
    static auto& _refs()
    {
        static hash_map<ObjectHandle, array_list<ObjectHandle>> map;
        return map;
    }

    Action<ObjectBase*> RuntimeObjectManager::OnPostEditChanged{};

    static inline ObjectHandle _NewId()
    {
        static uint64_t id = 0;
        ++id;

        ObjectHandle h;
        h.value = id;
        return h;
    }


    ObjectBase* RuntimeObjectManager::GetObject(const ObjectHandle& id) noexcept
    {
        if (id.is_empty())
            return nullptr;
        if (auto ptr = GetObjectManager().Get(id))
        {
            return ptr->OriginalObject.get();
        }
        return nullptr;
    }

    SPtr<ObjectBase> RuntimeObjectManager::GetSharedObject(const ObjectHandle& id) noexcept
    {
        if (id.is_empty())
            return nullptr;
        if (auto ptr = GetObjectManager().Get(id))
        {
            return ptr->OriginalObject;
        }
        return nullptr;
    }
    SPtr<ManagedPointer> RuntimeObjectManager::GetPointer(const ObjectHandle& id) noexcept
    {
        if (auto ptr = GetObjectManager().Get(id))
        {
            return ptr->ManagedPtr;
        }
        return nullptr;
    }



    bool RuntimeObjectManager::IsValid(const ObjectHandle& id) noexcept
    {
        if (id.is_empty())
            return false;
        if (auto ptr = GetObjectManager().Get(id))
        {
            return ptr->ManagedPtr->Pointer != nullptr;
        }
        return false;
    }

    void ManagedPointer::ReleaseStrong() noexcept
    {
        assert(m_strongCount > 0);
        if (--m_strongCount == 0 && Pointer)
            RuntimeObjectManager::DestroyObject(Handle);
    }

    void RuntimeObjectManager::RegisterObject(const SPtr<ObjectBase>& object, ObjectFlags flags)
    {
        assert(object && !object->m_objectHandle);
        const auto id = _NewId();
        auto pointer = mksptr(new ManagedPointer);
        pointer->Pointer = object.get();
        pointer->Handle = id;
        GetObjectManager().Map.emplace(id, RuntimeObjectPointerValue{id, object, std::move(pointer)});
        object->m_objectHandle = id;
        object->m_flags |= flags & ~OF_Destroying;
    }

    bool RuntimeObjectManager::DestroyObject(ObjectHandle id) noexcept
    {
        if (id.is_empty())
            return false;

        auto ptr = GetObjectManager().Get(id);
        if (ptr == nullptr) return true;

        if (const auto obj = ptr->OriginalObject.get())
        {
            if (obj->HasObjectFlags(OF_Destroying)) return true;
            obj->m_flags |= OF_Destroying;
            // Clean up observer/dependency relations before destroying
            {
                auto& deps = _depends();
                auto& refs = _refs();

                // id was a source: remove its subscriptions to dependencies
                auto refIt = refs.find(id);
                if (refIt != refs.end())
                {
                    for (auto& depHandle : refIt->second)
                    {
                        auto depIt = deps.find(depHandle);
                        if (depIt != deps.end())
                        {
                            erase(depIt->second, id);
                            if (depIt->second.empty())
                            {
                                deps.erase(depIt);
                            }
                        }
                    }
                    refs.erase(refIt);
                }

                // id was a dependency: remove it from other sources' subscriptions
                auto depIt = deps.find(id);
                if (depIt != deps.end())
                {
                    for (auto& srcHandle : depIt->second)
                    {
                        auto srcRefIt = refs.find(srcHandle);
                        if (srcRefIt != refs.end())
                        {
                            erase(srcRefIt->second, id);
                            if (srcRefIt->second.empty())
                            {
                                refs.erase(srcRefIt);
                            }
                        }
                    }
                    deps.erase(depIt);
                }
            }

            obj->OnDestroy();
            PersistentManager::Unregister(id);
            obj->m_objectHandle = {};
            GetObjectManager().Remove(id);

            return true;
        }

        return false;
    }

    void RuntimeObjectManager::GetData(size_t* total, size_t* place, size_t* alive)
    {
        size_t p = 0, a = 0;
        for (auto& item : GetObjectManager().Map)
        {
            auto& value = item.second;
            if (value.OriginalObject)
            {
                ++a;
            }
            else
            {
                if (value.ManagedPtr)
                {
                    ++p;
                }
            }
        }
        *total = GetObjectManager().Map.size();
        *place = p;
        *alive = a;
    }
    void RuntimeObjectManager::Terminate()
    {
        array_list<ObjectHandle> destroyList;
        for (const auto& [handle, value] : GetObjectManager().Map)
            if (value.IsValid() && value.OriginalObject->IsPersistent()) destroyList.push_back(handle);
        for (auto handle : destroyList) DestroyObject(handle);

        while (!GetObjectManager().Map.empty())
            DestroyObject(GetObjectManager().Map.begin()->first);
    }

    void RuntimeObjectManager::TickGCollect()
    {

    }

    void RuntimeObjectManager::ForEachObject(const std::function<void(const RuntimeObjectInfo&)>& func)
    {
        for (auto& item : GetObjectManager().Map)
        {
            auto& value = item.second;
            RuntimeObjectInfo info;
            info.Handle = value.Handle;
            info.Pointer = value.OriginalObject.get();
            info.ManagedCounter = value.ManagedPtr.use_count();
            info.StrongCounter = value.ManagedPtr->m_strongCount;
            func(info);
        }
    }

    void RuntimeObjectManager::NotifyDependencySource(ObjectHandle dest, DependencyObjectState id)
    {
        auto it = _depends().find(dest);
        if (it != _depends().end())
        {
            for (const auto& srcId : it->second)
            {
                if (ObjectPtrBase src{srcId})
                {
                    src->OnNotifyObserver(dest, id);
                }
            }
        }
    }

    void RuntimeObjectManager::RebuildMessageBox(ObjectBase* obj)
    {
        auto& deps = _depends();
        auto& refs = _refs();

        auto sourceHandle = obj->GetObjectHandle();

        auto it = refs.find(sourceHandle);
        if (it != refs.end())
        {
            for (auto& ref : it->second)
            {
                auto depIt = deps.find(ref);
                if (depIt != deps.end())
                {
                    erase(depIt->second, sourceHandle);
                    if (depIt->second.empty())
                    {
                        deps.erase(depIt);
                    }
                }
            }
            refs.erase(it);
        }

        array_list<ObjectHandle> dependencies;
        obj->GetSubscribeObserverHandles(dependencies);

        if (!dependencies.empty())
        {
            refs[sourceHandle] = dependencies;
            for (auto& dependency : dependencies)
            {
                deps[dependency].push_back(sourceHandle);
            }
        }
    }

    ObjectBase::ObjectBase()
    {
    }
    guid_t ObjectBase::GetAssetGuid() const noexcept
    {
        return PersistentManager::GetAssetGuid(m_objectHandle);
    }

    bool ObjectBase::IsPersistent() const noexcept
    {
        return !GetAssetGuid().is_empty();
    }

    RCPtr<ObjectBase> NewObject(Type* type, ObjectFlags flags)
    {
        if (!type || !type->IsSubclassOf(cltypeof<ObjectBase>())) return {};
        auto object = sptr_cast<ObjectBase>(type->CreateSharedInstance({}));
        if (!object) return {};
        RuntimeObjectManager::RegisterObject(object, flags);
        return RCPtr<ObjectBase>::FromHandle(object->GetObjectHandle());
    }

    void ObjectBase::Serialize(SerializeContext& context)
    {
        auto node = context.Node;
        ser::ReadWriteValue(node, *this);
    }

    void ObjectBase::CollectObjectReferences(array_list<ObjectHandle>& references) const
    {
        std::unordered_set<const Object*> visited;
        array_list<SPtr<Object>> visitedObjects;
        for (FieldInfo* field : GetType()->GetFieldInfos(TypeBinding::NonPublic))
            CollectReferenceValue(field->GetValue(this), references, visited, visitedObjects);
    }

    void ObjectBase::PostEditChange(FieldInfo* info)
    {
        RuntimeObjectManager::OnPostEditChanged.Invoke(this);
    }
    void ObjectBase::SetIndexName(index_string name) noexcept
    {
        m_name = name;
    }
    void ObjectBase::SetName(string_view name) noexcept
    {
        SetIndexName(name);
    }

    void ObjectBase::OnNotifyObserver(ObjectHandle inDependency, DependencyObjectState msg)
    {
    }

    void ObjectBase::RebuildObserver()
    {
        RuntimeObjectManager::RebuildMessageBox(this);
    }

    void ObjectBase::OnDestroy()
    {

    }
    void ObjectBase::SendOuterDependencyMsg(DependencyObjectState msg) const
    {
        RuntimeObjectManager::NotifyDependencySource(GetObjectHandle(), msg);
    }


} // namespace pulsar
