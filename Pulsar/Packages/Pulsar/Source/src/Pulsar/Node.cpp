#include "Node.h"
#include <CoreLib/TypeHandle.h>
#include "Scene.h"
#include "World.h"
#include <Pulsar/Components/Component.h>
#include <Pulsar/Logger.h>
#include <CoreLib.Serialization/ReadWriteValue.h>
#include <Pulsar/TransformUtil.h>
#include <stack>
#include <utility>

using namespace std;

namespace pulsar
{
    void Node::Serialize(SerializeContext& context)
    {
        auto node = context.Node;
        ser::Field(node, "IsActive", m_active);
        ser::Field(node, "Layer", m_layer);
        context.EmbeddedField("Components", m_components);
        ser::Field(node, "TemplateSource", m_templateLocalId);
        ObjectPtr<NodeCollection> collection;
        if (m_ownerCollection) collection = ObjectPtr<NodeCollection>::FromHandle(m_ownerCollection->GetObjectHandle());
        ser::Field(node, "Collection", collection);
        if (node.IsReading())
        {
            RemoveMissingSceneObjects(m_components);
            m_ownerCollection = collection.GetPtr();
            m_transform = cast<TransformComponent>(GetComponent(cltypeof<TransformComponent>()));
        }
    }

    void Node::PostLoad()
    {
        base::PostLoad();
        if (m_transform) m_transform->MakeTransformChanged();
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
        if (!m_isBegun) return;
        if (auto parent = GetParent(); parent && !parent->GetIsActive()) return;
        OnParentActiveChanged();
    }
    ObjectPtr<Node> Node::GetParent() const
    {
        if (auto p = GetTransform()->GetParent())
        {
            return p->GetNode();
        }
        return {};
    }
    bool Node::SetParent(ObjectPtr<Node> parent)
    {
        if (!m_transform || parent.IsMissing() || (parent && !parent->GetTransform())) return false;
        return m_transform->SetParent(parent ? parent->GetTransform() : nullptr);
    }
    void Node::OnActive()
    {
        auto components = *m_components;
        for (auto& component : components)
            if (component) BeginComponent(component.Weak());
    }
    void Node::OnInactive()
    {
        EndPlay();
        auto components = *m_components;
        for (auto& component : components)
            EndComponent(component.Weak());
    }

    void Node::OnParentActiveChanged()
    {
        if (!m_isBegun) return;
        if (GetIsActive())
        {
            OnActive();
            if (GetRuntimeWorld()->GetPlaying()) BeginPlay();
        }
        else
        {
            OnInactive();
        }
        auto children = *GetTransform()->GetChildren();
        for (const auto& child : children)
        {
            if (!child) continue;
            auto node = child->GetNode();
            if (node && node->GetIsActiveSelf()) node->OnParentActiveChanged();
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
        this->m_components = mksptr(new List<RCPtr<Component>>);
    }
    Node::~Node()
    {

    }

    void Node::OnDestroy()
    {
        base::OnDestroy();

        if (auto transform = GetTransform())
        {
            transform->SetParent(nullptr);
            auto children = *transform->GetChildren();
            for (const auto& child : children)
                if (child) DestroyObject(child->GetNode());
        }

        for (auto& comp : *m_components)
        {
            DestroyObject(comp);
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
        if (!m_isBegun) return;
        if (GetIsActive())
        {
            OnInactive();
        }
        m_isBegun = false;
    }

    void Node::BeginPlay()
    {
        if (m_isPlaying) return;
        m_isPlaying = true;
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
        if (!m_isPlaying) return;
        m_isPlaying = false;
        auto comps = *this->m_components;
        for (auto& comp : comps)
        {
            if (comp)
            {
                comp->EndPlay();
            }
        }
    }

    ObjectPtr<Component> Node::AddComponent(Type* type, ObjectFlags flags)
    {
        if (!type || !type->IsSubclassOf(cltypeof<Component>())) return {};
        if (HasObjectFlags(OF_Transient)) flags |= OF_Transient;
        auto component = cast<Component>(NewObject(type, flags));
        if (!component) return {};
        component->m_ownerNode = self_ptr();
        component->m_ownerNodePtr = this;

        bool isTransform = type->IsSubclassOf(cltypeof<TransformComponent>());
        if (!m_components->empty() && isTransform)
        {
            DestroyObject(m_components->at(0));
            m_components->at(0) = component;
        }
        else
        {
            this->m_components->push_back(component);
        }
        if (isTransform)
        {
            m_transform = cast<TransformComponent>(component.Weak());
        }

        if (m_isBegun && GetIsActive())
        {
            BeginComponent(component.Weak());
            component->OnTransformChanged();
            if (m_isPlaying)
            {
                component->BeginPlay();
            }
        }

        return component.Weak();
    }

    void Node::DestroyComponent(ObjectPtr<Component> component)
    {
        auto it = std::ranges::find(*m_components, component.GetHandle(), &RCPtr<Component>::GetHandle);
        if (it == m_components->end())
        {
            return;
        }
        if (m_isBegun && GetIsActive())
        {
            if (m_isPlaying)
            {
                component->EndPlay();
            }
            EndComponent(component);
        }
        DestroyObject(component);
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
                return item.Weak();
            }
        }
        return nullptr;
    }

    void Node::GetAllComponents(array_list<ObjectPtr<Component>>& list)
    {
        for (auto& item : *this->m_components)
        {
            list.push_back(item.Weak());
        }
    }
    array_list<ObjectPtr<Component>> Node::GetAllComponentArray() const
    {
        array_list<ObjectPtr<Component>> result;
        result.reserve(m_components->size());
        for (const auto& component : *m_components) result.push_back(component.Weak());
        return result;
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
} // namespace pulsar
