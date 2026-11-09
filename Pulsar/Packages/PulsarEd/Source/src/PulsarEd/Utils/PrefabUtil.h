#pragma once
#include "Pulsar/Prefab.h"
#include "Pulsar/Scene.h"
#include "PulsarEd/Assembly.h"

namespace pulsared
{
    class PrefabUtil final
    {
    public:
        static ObjectPtr<Scene> NewSceneFromPrefab(ObjectPtr<Prefab> prefab);
        static void OpenPrefab(ObjectPtr<Prefab> prefab);
        static void ClosePrefabMode();
    };
}
