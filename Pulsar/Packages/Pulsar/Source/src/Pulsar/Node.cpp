#include "Node.h"
#include <CoreLib/TypeHandle.h>
#include "Scene.h"
#include "World.h"
#include <Pulsar/Components/Component.h>
#include <Pulsar/Logger.h>
#include <CoreLib.Serialization/ReadWriteArchiveValue.h>
#include <Pulsar/TransformUtil.h>
#include <stack>
#include <utility>

using namespace std;

namespace pulsar
{
    void Node::BeginSerialize(ser::Archive& s)
    {
        if (s.IsWriting())
        {
            auto name = GetName();
            ser::ArchiveField(s, "Name", name);
            ser::ArchiveField(s, "IsActive", m_active);
            ser::ArchiveField(s, "Layer", m_layer);
            size_t count = m_components->size();
            auto components = s.Field("Components");
            if (components.Array(count))
            {
                for (size_t i = 0; i < count; ++i)
                {
                    auto& component = m_components->at(i);
                    auto item = components.Element(i);
                    if (item.Object())
                    {
                        TypeHandle typeHandle{ component->GetType() };
                        ser::ArchiveField(item, "$type", typeHandle);
                        std::string idStr = component->GetSceneObjectGuid().to_string();
                        ser::ArchiveField(item, "Id", idStr);
                        component->Serialize(item);   // fields inline at the component element
                    }
                }
            }
        }
        else
        {
            std::string name;
            if (ser::ArchiveField(s, "Name", name))
            {
                SetName(name);
            }
            ser::ArchiveField(s, "IsActive", m_active);
            ser::ArchiveField(s, "Layer", m_layer);
            // stub pass: create components and register them in the object table;
            // component data is filled in EndSerialize, after every node exists.
            size_t count = 0;
            auto components = s.Field("Components");
            if (components.Array(count))
            {
                for (size_t i = 0; i < count; ++i)
                {
                    auto item = components.Element(i);
                    if (item.Object())
                    {
                        TypeHandle typeHandle;
                        const bool typeValid = ser::ArchiveField(item, "$type", typeHandle);
                        std::string idStr;
                        const bool idValid = ser::ArchiveField(item, "Id", idStr);
                        if (typeValid && idValid && typeHandle &&
                            typeHandle.Value->IsSubclassOf(Component::StaticType()))
                        {
                            auto comp = ConstructComponent(typeHandle.Value, guid_t::parse(idStr));
                            GetOwnerNodeCollection()->RegisterSceneObject(comp->GetSceneObjectGuid(), comp);
                        }
                    }
                }
            }
        }
    }

    void Node::BeginInstantiate(const ObjectPtr<Node>& src, SceneObjectTable* objectTable)
    {
        // 复制节点级别的纯值字段，不触发任何生命周期回调
        m_active = src->m_active;
        m_layer = src->m_layer;
        // 为每个 srcComp 创建对应新组件（新 GUID），并以 srcComp 旧 GUID 作为 key 注册进重定向表
        for (auto& srcComp : src->GetAllComponentArray())
        {
            auto newComp = ConstructComponent(srcComp->GetType());
            objectTable->emplace(srcComp->GetSceneObjectGuid(), newComp);
        }
    }

    void Node::EndInstantiate(const ObjectPtr<Node>& src, SceneObjectTable* objectTable)
    {
        // 反序列化每个 component 的数据，SceneObjectPtr 引用通过 objectTable 重定向
        auto& srcComps = src->GetAllComponentArray();
        auto& newComps = GetAllComponentArray();
        assert(srcComps.size() == newComps.size());
        for (size_t i = 0; i < srcComps.size(); ++i)
        {
            ser::ArchiveValue root;
            root.SetObject();
            auto writeS = CreateObjectArchive(root);
            srcComps[i]->Serialize(writeS);
            const auto& readRoot = root;
            auto readS = CreateObjectArchive(readRoot);
            newComps[i]->Serialize(readS);
            ResolveSceneObjectReferences(*newComps[i].GetObjectPointer(), *objectTable,
                src->GetOwnerNodeCollection()->GetAssetGuid());
        }
    }

    void Node::EndSerialize(ser::Archive& s)
    {
        if (s.IsWriting())
            return;
        size_t count = 0;
        auto components = s.Field("Components");
        if (components.Array(count))
        {
            for (size_t i = 0; i < count; ++i)
            {
                auto item = components.Element(i);
                if (item.Object())
                {
                    std::string idStr;
                    if (ser::ArchiveField(item, "Id", idStr))
                    {
                        const auto guid = guid_t::parse(idStr);
                        Component* target = nullptr;
                        for (auto& component : *m_components)
                        {
                            if (component->GetSceneObjectGuid() == guid)
                            {
                                target = component.GetPtr();
                                break;
                            }
                        }
                        if (target)
                        {
                            target->Serialize(item);
                            GetOwnerNodeCollection()->ResolveSceneObjectReferences(*target);
                        }
                        else
                        {
                            auto log = std::format(
                                "During the deserialization process in Node, the component cannot be created. node: {}, comp-id: {}",
                                this->GetName(), idStr);
                            Logger::Log(log, LogLevel::Warning);
                        }
                    }
                }
            }
        }
    }
    bool Node::GetIsActive() const
    {
        ObjectPtr<Node> node = self_ptr();
        while (node)
        {
            if (!node->GetIsActiveSelf())
            {
                return false;
            }
            if (auto parent = node->GetTransform()->GetParent())
            {
                node = parent->GetNode();
            }
            else
            {
                node = nullptr;
            }
        }
        return true;
    }
    void Node::SetIsActiveSelf(bool value)
    {
        if (m_active == value)
        {
            return;
        }
        m_active = value;

        for (auto child : *GetTransform()->GetChildren())
        {
            if (child->GetNode()->GetIsActiveSelf())
            {
                child->GetNode()->OnParentActiveChanged();
            }
        }
        if (value)
            OnActive();
        else
            OnInactive();
    }
    ObjectPtr<Node> Node::GetParent() const
    {
        if (auto p = GetTransform()->GetParent())
        {
            return p->GetNode();
        }
        return {};
    }
    void Node::SetParent(ObjectPtr<Node> parent)
    {
        // 如果当前是 root 节点，从 collection 的 rootNodes 里移除
        auto collection = GetOwnerNodeCollection();
        if (collection && !GetTransform()->GetParent())
        {
            collection->UnregisterRootNode(self_ptr());
        }
        GetTransform()->SetParent(parent->GetTransform());
    }
    void Node::OnActive()
    {
        for (auto& comp : *m_components)
        {
            BeginComponent(comp);
        }
    }
    void Node::OnInactive()
    {
        for (auto& comp : *m_components)
        {
            EndComponent(comp);
        }
    }

    void Node::OnParentActiveChanged()
    {
        if (m_isBegun)
        {
            if (GetIsActive())
            {
                OnActive();
            }
            else
            {
                OnInactive();
            }
        }
    }

    void Node::OnTransformChanged()
    {
        for (auto& comp : *this->m_components)
        {
            comp->OnTransformChanged();
        }
    }
    ObjectPtr<TransformComponent> Node::GetTransform() const
    {
        return m_transform;
    }
    BoxSphereBounds3f Node::GetBounds()
    {
        BoxSphereBounds3f bounds{};
        bool initialized = false;
        for (auto& comp : *m_components)
        {
            if (comp->HasBounds())
            {
                if (!initialized)
                {
                    bounds = comp->GetBoundsWS();
                    initialized = true;
                }
                else
                {
                    bounds = bounds + comp->GetBoundsWS();
                }
            }
        }
        return bounds;
    }

    Node::Node()
    {
        m_flags |= OF_LifecycleManaged;
        this->m_components = mksptr(new List<ObjectPtr<Component>>);
    }
    Node::~Node()
    {

    }

    void Node::OnConstruct()
    {
        this->AddComponent<TransformComponent>();
    }

    void Node::OnDestroy()
    {
        base::OnDestroy();

        for (auto& child : *GetTransform()->GetChildren())
        {
            DestroyObject(child->GetNode());
        }

        for (auto& comp : *m_components)
        {
            DestroyObject(comp, true);
        }
    }

    void Node::BeginNode(NodeCollection* collection)
    {
        assert(!m_isBegun);
        m_ownerCollection = collection;
        m_isBegun = true;
        if (GetIsActive())
        {
            OnActive();
        }
    }

    void Node::EndNode()
    {
        if (GetIsActive())
        {
            OnInactive();
        }
        m_isBegun = false;
    }

    void Node::BeginPlay()
    {
        auto comps = *this->m_components;
        for (auto& comp : comps)
        {
            if (comp)
            {
                comp->BeginPlay();
            }
        }
    }

    void Node::EndPlay()
    {
        auto comps = *this->m_components;
        for (auto& comp : comps)
        {
            if (comp)
            {
                comp->EndPlay();
            }
        }
    }

    ObjectPtr<Component> Node::ConstructComponent(Type* type, const guid_t& guid)
    {
        Object_sp obj = type->CreateSharedInstance({});
        SPtr<Component> newComponent = sptr_cast<Component>(obj);
        newComponent->SceneObjectConstruct(guid);

        ObjectPtr<Component> component = ObjectPtr<Component>::UnsafeCreate(newComponent->GetObjectHandle());

        // init
        component->m_ownerNode = self_ptr();
        component->m_ownerNodePtr = this;

        bool isTransform = type->IsSubclassOf(cltypeof<TransformComponent>());
        if (!m_components->empty() && isTransform)
        {
            DestroyObject(m_components->at(0), true);
            m_components->at(0) = component;
        }
        else
        {
            this->m_components->push_back(component);
        }
        if (isTransform)
        {
            m_transform = cast<TransformComponent>(component);
        }

        return component;
    }

    ObjectPtr<Component> Node::AddComponent(Type* type, ObjectFlags flags)
    {
        auto component = ConstructComponent(type, {});
        if (flags != OF_NoFlag)
        {
            component->SetObjectFlags(component->GetObjectFlags() | flags);
        }

        if (m_isBegun && GetOwnerNodeCollection()->GetWorld())
        {
            BeginComponent(component);
            component->OnTransformChanged();
            if (GetRuntimeWorld()->GetPlaying())
            {
                component->BeginPlay();
            }
        }

        return component;
    }

    void Node::DestroyComponent(ObjectPtr<Component> component)
    {
        auto it = std::ranges::find(*m_components, component);
        if (it == m_components->end())
        {
            return;
        }
        if (m_isBegun)
        {
            if (GetRuntimeWorld()->GetPlaying())
            {
                component->EndPlay();
            }
            EndComponent(component);
        }
        DestroyObject(component, true);
        m_components->erase(it);
    }
    int Node::IndexOf(ObjectPtr<Component> component) const
    {
        const auto count = GetComponentCount();
        for (int i = 0; i < count; ++i)
        {
            if (m_components->at(i) == component)
            {
                return i;
            }
        }
        return -1;
    }

    ObjectPtr<Component> Node::GetComponent(Type* type) const
    {
        for (auto& item : *this->m_components)
        {
            if (type->IsInstanceOfType(item.GetPtr()))
            {
                return item;
            }
        }
        return nullptr;
    }

    void Node::GetAllComponents(array_list<ObjectPtr<Component>>& list)
    {
        for (auto& item : *this->m_components)
        {
            list.push_back(item);
        }
    }
    const array_list<ObjectPtr<Component>>& Node::GetAllComponentArray() const
    {
        return *this->m_components;
    }

    void Node::SendMessage(MessageId id)
    {
        if (!m_isBegun)
        {
            return;
        }
    }

    void Node::OnTick(Ticker ticker)
    {
        auto comps = *this->m_components;
        for (auto& comp : comps)
        {
            if (comp)
            {
                comp->OnTick(ticker);
            }
        }
    }
    void Node::SetLayer(int32_t layer)
    {
        m_layer = layer;
    }

    void Node::BeginComponent(Component_ref component)
    {
        component->BeginComponent();
    }

    void Node::EndComponent(Component_ref component)
    {
        if (component)
        {
            component->EndComponent();
        }
    }

    World* Node::GetRuntimeWorld() const
    {
        if (m_isBegun && m_ownerCollection)
        {
            return m_ownerCollection->GetWorld();
        }
        return nullptr;
    }
    void Node::GetDependenciesAsset(array_list<guid_t>& deps) const
    {
        for (auto& comp : *m_components)
        {
            comp->GetDependenciesAsset(deps);
        }
    }

} // namespace pulsar
