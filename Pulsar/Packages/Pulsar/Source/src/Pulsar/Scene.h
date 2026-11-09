#pragma once

#include "Prefab.h"

#include <Pulsar/AssetObject.h>
#include <Pulsar/Assets/CubeMap.h>
#include <Pulsar/Assets/NodeCollection.h>
#include <Pulsar/Node.h>
#include <Pulsar/ObjectBase.h>
#include <Pulsar/Settings/SceneSettings.h>
#include <vector>

namespace pulsar
{
    class Node;
    class World;

    class Scene : public NodeCollection
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::Scene, NodeCollection);
        CORELIB_CLASS_ATTR(new AssetIconAttribute("PulsarEd/Icons/scene.png"));
        DECL_OBJECTPTR_SELF
    public:
        Scene();
        virtual ~Scene() override = default;

        void Serialize(ser::Archive& s) override;

        // Scene 特有：直射光/SkyLight 注册
        void OnAddNode(ObjectPtr<Node> node) override;
        void OnRemoveNode(ObjectPtr<Node> node) override;

        static ObjectPtr<Scene> StaticCreate(string_view name);

        SceneRuntimeEnvironment* GetRuntimeEnvironment() override { return &m_runtimeEnvironment; }
        SceneSettings* GetSettings() { return m_settings.get(); }

    protected:
        void OnDestroy() override;
    private:
        SceneRuntimeEnvironment m_runtimeEnvironment{};

        CORELIB_REFL_DECL_FIELD(m_settings);
        SPtr<SceneSettings> m_settings;
    };
    DECL_PTR(Scene);
}

