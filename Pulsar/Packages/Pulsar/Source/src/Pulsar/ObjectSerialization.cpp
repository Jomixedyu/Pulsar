#include "ObjectSerialization.h"
#include "Asset.h"
#include "Scene.h"
#include "Logger.h"
#include <algorithm>

namespace pulsar
{
    namespace
    {
        ObjectPtrBase ToPointer(Object* object)
        {
            auto* target = dynamic_cast<ObjectBase*>(object);
            return target ? ObjectPtrBase(target->GetObjectHandle()) : ObjectPtrBase{};
        }

        ObjectPtrBase ResolveAsset(const string& text)
        {
            guid_t guid;
            if (!guid_t::try_parse(text, guid)) return {};
            return PersistentManager::GetLoadedAssetByGuid(guid);
        }

        class GraphReferences final : public ser::ReferenceSerializer, public IEmbeddedObjectWriter
        {
        public:
            enum class Mode { Asset, Copy };

            GraphReferences(ObjectBase* root, AssetObjectTable& objects, Mode mode, const AssetObjectTable* previous = nullptr)
                : m_root(root), m_objects(objects), m_mode(mode), m_previous(previous)
            {
                if (previous)
                    for (const auto& [id, handle] : previous->Handles) m_lastId = std::max(m_lastId, id);
            }

            bool Write(AssetSaveData& output, BulkSerializer& bulk)
            {
                auto writer = ser::NodeAccessor::CreateWriter(output.Data, this);
                writer.PrepareObject();
                output.Meta.RootObject = Enqueue(m_root);
                if (!output.Meta.RootObject) return false;
                writer.Field("RootObject").Write(output.Meta.RootObject);
                auto records = writer.Field("Objects");
                records.PrepareObject();
                for (size_t index = 0; index < m_queue.size(); ++index)
                {
                    const auto object = m_queue[index];
                    if (!object) return false;
                    const auto id = m_objects.GetLocalId(object.GetHandle());
                    output.Meta.Objects.emplace(id, AssetObjectInfo{object->GetType()->GetName(), object->GetName()});
                    auto data = records.Field(std::to_string(id));
                    data.PrepareObject();
                    SerializeContext context(data, bulk, this);
                    object->Serialize(context);
                    if (writer.HasError()) return false;
                }
                for (auto& pending : m_pending)
                {
                    if (!pending.Target) { pending.Field.WriteNull(); continue; }
                    auto id = m_objects.GetLocalId(pending.Target.GetHandle());
                    if (!id)
                    {
                        Logger::Log("Cannot save '" + m_root->GetName() + "': " + pending.Target->GetType()->GetName() +
                            " (handle " + pending.Target.GetHandle().to_string() + ") is neither an independent asset nor explicitly embedded.", LogLevel::Error);
                        return false;
                    }
                    pending.Field.Write(id);
                }
                output.Meta.Dependencies.assign(m_dependencies.begin(), m_dependencies.end());
                std::ranges::sort(output.Meta.Dependencies, {}, [](const auto& guid) { return guid.to_string(); });
                return true;
            }

            bool Read(const ser::Value& input, BulkSerializer& bulk, bool skipRoot = false)
            {
                auto reader = ser::NodeAccessor::CreateReader(input, this);
                AssetLocalId rootId{};
                auto records = reader.Field("Objects");
                if (!reader.Field("RootObject").TryRead(rootId) || !rootId || m_objects.Find(rootId).GetPtr() != m_root ||
                    !records.PrepareObject() || records.GetFieldNames().size() != m_objects.Handles.size()) return false;
                for (const auto& [id, handle] : m_objects.Handles)
                {
                    if (skipRoot && id == rootId) continue;
                    auto* object = RuntimeObjectManager::GetObject(handle);
                    auto data = records.Field(std::to_string(id));
                    if (!object || !data.PrepareObject()) return false;
                    SerializeContext context(data, bulk);
                    object->Serialize(context);
                    if (reader.HasError()) return false;
                }
                return true;
            }

            void WriteEmbedded(ser::NodeAccessor node, ObjectBase* target) override
            {
                if (target != m_root && (target->IsPersistent() || IsForeignSceneObject(target)))
                {
                    Logger::Log("Cannot embed an independent asset or foreign scene object: " + target->GetName(), LogLevel::Error);
                    node.Fail();
                    return;
                }
                const auto id = Enqueue(target);
                if (id) node.Write(id);
                else node.Fail();
            }

            void WriteReference(ser::NodeAccessor node, Object* object) override
            {
                auto* target = dynamic_cast<ObjectBase*>(object);
                if (!target || target->HasObjectFlags(OF_Transient | OF_Destroying)) { node.WriteNull(); return; }
                auto handle = target->GetObjectHandle();
                if (m_mode == Mode::Copy)
                {
                    node.Write(handle.value);
                    return;
                }
                if (auto id = m_objects.GetLocalId(handle))
                {
                    node.Write(id);
                    return;
                }
                if (IsForeignSceneObject(target))
                {
                    Logger::Log("Cannot save a cross-scene reference to " + target->GetName(), LogLevel::Error);
                    node.Fail();
                    return;
                }
                if (auto guid = target->GetAssetGuid())
                {
                    m_dependencies.insert(guid);
                    node.Write(guid.to_string());
                    return;
                }
                m_pending.push_back({node, ObjectPtr<ObjectBase>::FromHandle(handle)});
            }

            Object* ReadReference(ser::NodeAccessor node) override
            {
                if (node.IsNull()) return nullptr;
                if (node.Type() == ser::ValueType::String)
                {
                    string text;
                    guid_t guid;
                    if (!node.TryRead(text) || !guid_t::try_parse(text, guid) || guid.is_empty()) { node.Fail(); return nullptr; }
                    auto target = PersistentManager::GetLoadedAssetByGuid(guid);
                    if (target && dynamic_cast<Scene*>(target.GetPtr())) { node.Fail(); return nullptr; }
                    return target.GetPtr();
                }
                AssetLocalId id{};
                if (!node.TryRead(id) || !id) { node.Fail(); return nullptr; }
                if (m_mode == Mode::Copy && !m_objects.Handles.contains(id))
                {
                    ObjectHandle handle;
                    handle.value = id;
                    return RuntimeObjectManager::GetObject(handle);
                }
                return m_objects.Find(id).GetPtr();
            }

        private:
            struct PendingReference
            {
                ser::NodeAccessor Field;
                ObjectPtr<ObjectBase> Target;
            };

            bool IsForeignSceneObject(ObjectBase* target) const
            {
                auto* member = dynamic_cast<SceneObject*>(target);
                return dynamic_cast<Scene*>(target) || (member && member->GetOwnerNodeCollection() != m_root);
            }

            AssetLocalId Enqueue(ObjectBase* object)
            {
                auto handle = object->GetObjectHandle();
                if (auto id = m_objects.GetLocalId(handle)) return id;
                AssetLocalId id = m_mode == Mode::Copy ? handle.value : 0;
                if (m_previous) id = m_previous->GetLocalId(handle);
                if (!id) id = ++m_lastId;
                if (!id) return 0;
                m_objects.Add(id, handle);
                m_queue.push_back(ObjectPtr<ObjectBase>::FromHandle(handle));
                return id;
            }

            ObjectBase* m_root;
            AssetObjectTable& m_objects;
            Mode m_mode;
            array_list<PendingReference> m_pending;
            const AssetObjectTable* m_previous = nullptr;
            AssetLocalId m_lastId = 0;
            array_list<ObjectPtr<ObjectBase>> m_queue;
            hash_set<guid_t> m_dependencies;
        };
    }

    void ReadWriteValue(ser::NodeAccessor node, ObjectPtrBase& value)
    {
        if (!node.IsValid()) return;
        if (auto* references = node.GetReferences())
        {
            if (node.IsWriting()) references->WriteReference(node, value.GetObjectPointer());
            else value = ToPointer(references->ReadReference(node));
            return;
        }
        if (node.IsWriting())
        {
            if (value && value->IsPersistent()) node.Write(value->GetAssetGuid().to_string());
            else node.WriteNull();
        }
        else if (node.IsNull()) value.Reset();
        else
        {
            string text;
            if (node.TryRead(text)) value = ResolveAsset(text);
        }
    }

    void ReadWriteValue(ser::NodeAccessor node, RCPtrBase& value)
    {
        auto reference = value.Weak();
        ReadWriteValue(node, reference);
        if (node.IsReading() && !node.HasError()) value = reference.Lock();
    }

    template<typename Pointer>
    void BasicBoxingObjectPtr<Pointer>::SetPointer(Object* object)
    {
        SetHandle(ToPointer(object).GetHandle());
    }

    template<typename Pointer>
    void BasicBoxingObjectPtr<Pointer>::IStringify_Parse(const string& value)
    {
        SetHandle(ResolveAsset(value).GetHandle());
    }

    template<typename Pointer>
    string BasicBoxingObjectPtr<Pointer>::IStringify_Stringify()
    {
        return ptr && ptr->IsPersistent() ? ptr->GetAssetGuid().to_string() : string{};
    }

    template class BasicBoxingObjectPtr<ObjectPtrBase>;
    template class BasicBoxingObjectPtr<RCPtrBase>;

    bool Asset::Serialize(AssetSaveData& output)
    {
        if (!m_rootObject) return false;
        output = {};
        output.Meta.Guid = m_guid;
        m_bulkData.ClearPendingSave();
        AssetBulkSerializer bulk(m_bulkData);
        GraphReferences references(m_rootObject.GetPtr(), output.Objects, GraphReferences::Mode::Asset, &m_objects);
        return references.Write(output, bulk);
    }

    bool Asset::DeserializeObjects(const ser::Value& data)
    {
        if (!m_rootObject) return false;
        AssetBulkSerializer bulk(m_bulkData);
        GraphReferences references(m_rootObject.GetPtr(), m_objects, GraphReferences::Mode::Asset);
        return references.Read(data, bulk);
    }

    bool CopyObjectGraph(const ObjectPtrBase& root, ObjectTable& remap)
    {
        if (!root || cast<SceneObject>(root)) return false;
        CopyBulkSerializer bulk;
        AssetSaveData snapshot;
        GraphReferences writer(root.GetObjectPointer(), snapshot.Objects, GraphReferences::Mode::Copy);
        if (!writer.Write(snapshot, bulk)) return false;

        AssetObjectTable targets;
        array_list<RCPtr<ObjectBase>> copies;
        const bool skipRoot = remap.contains(root.GetHandle());
        auto rollback = [&]()
        {
            for (const auto& object : copies) DestroyObject(object);
            for (const auto& [id, handle] : targets.Handles)
                if (!skipRoot || id != snapshot.Meta.RootObject) remap.erase(snapshot.Objects.Handles.at(id));
        };
        for (const auto& [id, info] : snapshot.Meta.Objects)
        {
            auto source = snapshot.Objects.Find(id);
            if (skipRoot && id == snapshot.Meta.RootObject)
            {
                targets.Add(id, remap.at(root.GetHandle()).GetHandle());
                continue;
            }
            auto object = NewObject(source->GetType());
            if (!object) { rollback(); return false; }
            object->SetName(info.Name);
            targets.Add(id, object.GetHandle());
            remap.emplace(source.GetHandle(), object);
            copies.push_back(object);
        }
        GraphReferences reader(targets.Find(snapshot.Meta.RootObject).GetPtr(), targets, GraphReferences::Mode::Copy);
        if (!reader.Read(snapshot.Data, bulk, skipRoot)) { rollback(); return false; }
        for (const auto& object : copies) object->PostLoad();
        return true;
    }

    RCPtr<ObjectBase> InstantiateAsset(const ObjectPtrBase& object)
    {
        ObjectTable remap;
        if (!CopyObjectGraph(object, remap)) return {};
        return remap.at(object.GetHandle());
    }
}
