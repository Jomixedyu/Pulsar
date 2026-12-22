#include "Components/Component.h"
#include <CoreLib.Serialization/ReadWriteValue.h>


#include <Pulsar/Asset.h>
#include <Pulsar/Components/Component.h>
#include <Pulsar/Node.h>
#include <Pulsar/Rendering/RenderObjectProxy.h>
#include <Pulsar/World.h>
#include "Pulsar/Scene.h"

namespace pulsar
{


    void Component::Serialize(SerializeContext& context)
    {
        auto node = context.Node;
        ser::ReadWriteValue(node, *this);
        ser::Field(node, "Node", m_ownerNode);
        if (node.IsReading()) m_ownerNodePtr = m_ownerNode.GetPtr();
    }

    ObjectPtr<Component> Component::GetMasterComponent() const
    {
        return m_masterComponent;
    }
    World* Component::GetWorld() const
    {
        return GetNode()->GetRuntimeWorld();
    }
    ObjectPtr<TransformComponent> Component::GetTransform() const
    {
        return m_ownerNode->GetTransform();
    }

    void Component::OnReceiveMessage(MessageId id)
    {

    }
    void Component::SendMessage(MessageId msgid)
    {
        OnReceiveMessage(msgid);
    }
    bool Component::EqualsComponentType(Type* type)
    {
        return this->GetType() == type;
    }

    void Component::OnTick(Ticker ticker)
    {
    }
    string ComponentInfoManager::GetFriendlyComponentName(Type* type)
    {
        string name = type->GetShortName();

        static char com_str[] = "Component";
        if (name.ends_with("Component"))
        {
            name = name.substr(0, name.size() - sizeof(com_str) + 1);
        }
        return StringUtil::FriendlyName(name);
    }

    NodeCollection* Component::GetOwnerNodeCollection() const
    {
        if (m_ownerNode)
            return m_ownerNode->GetOwnerNodeCollection();
        return nullptr;
    }

    void Component::BeginComponent()
    {
        m_isBegun = true;

        if (m_canDrawGizmo && !HasObjectFlags(OF_Preview))
        {
            GetWorld()->GetGizmosManager().AddGizmoComponent(self_ptr());
        }
    }
    void Component::EndComponent()
    {
        m_isBegun = false;

        if (m_canDrawGizmo && !HasObjectFlags(OF_Preview))
        {
            GetWorld()->GetGizmosManager().RemoveGizmoComponent(self_ptr());
        }
    }
} // namespace pulsar
