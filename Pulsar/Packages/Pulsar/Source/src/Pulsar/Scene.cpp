#include "Components/ConstDataComponent.h"

#include <CoreLib.Serialization/DataSerializer.h>
#include <CoreLib.Serialization/ReadWriteValue.h>
#include <Pulsar/Node.h>
#include <Pulsar/Scene.h>
#include <ranges>

namespace pulsar
{
    void Scene::OnAddNode(ObjectPtr<Node> node)
    {
        base::OnAddNode(node);
    }

    void Scene::OnRemoveNode(ObjectPtr<Node> node)
    {
        base::OnRemoveNode(node);
    }

    void Scene::Serialize(SerializeContext& context)
    {
        auto node = context.Node;
        base::Serialize(context);
        ser::Field(node, "Settings", m_settings);
    }

    Scene::Scene()
        : m_settings(mksptr(new SceneSettings()))
    {
    }

    RCPtr<Scene> Scene::StaticCreate(string_view name)
    {
        auto self = NewObject<Scene>();
        self->SetIndexName(name);
        self->SetObjectFlags(self->GetObjectFlags() | OF_Instantiable);

        return self;
    }

    void Scene::OnDestroy()
    {
        base::OnDestroy();
    }
} // namespace pulsar
