#include "World.h"
#include "Application.h"
#include "Input.h"

#include <Pulsar/Logger.h>
#include <Pulsar/Scene.h>
#include <Pulsar/Assets/NodeCollection.h>

#include "Components/RenderComponent.h"
#include "Components/SceneCaptureComponent.h"
#include "Physics2D/PhysicsWorld2D.h"
#include "Physics3D/PhysicsWorld3D.h"
#include "Rendering/LightingData.h"
#include "Rendering/RenderThread.h"
#include "Rendering/SceneViewProxy.h"
#include "Subsystems/Subsystem.h"
#include "Subsystems/WorldSubsystem.h"

namespace pulsar
{
    static hash_set<World*> gWorlds;
    const hash_set<World*>& World::GetAllWorlds()
    {
        return gWorlds;
    }
    World::World()
        : m_gizmosManager(this), m_inputContext(new InputContext())
    {
        gWorlds.insert(this);
    }

    string World::GetWorldName() const
    {
        if (auto scene = GetFocusScene())
            return scene->GetName();
        return {};
    }

    World::~World()
    {
        // Lifecycle is explicit: a begun world must be ended via OnWorldEnd before
        // destruction (teardown can throw / dispatch, neither is safe in a dtor).
        assert((!m_worldBegun || m_worldEnded) && "World destroyed without OnWorldEnd");
        delete m_inputContext;
        gWorlds.erase(this);
        TeardownRenderScene();
    }

    void World::OnDuplicated(World* target)
    {
        for (size_t i = 1; i < m_scenes.size(); ++i)
        {
            target->LoadScene(m_scenes[i]->InstantiateRuntime());
        }
    }

    void World::BeginPlay()
    {
        if (m_isPlaying)
            return;
        m_isPlaying = true;
        for (auto& subsystem : m_subsystems)
        {
            subsystem->OnBeginPlay();
        }
        auto scenes = m_scenes;
        for (auto& scene : scenes)
        {
            if (scene)
            {
                scene->BeginPlay();
            }
        }

        BeginSimulate();
    }

    void World::EndPlay()
    {
        if (!m_isPlaying)
            return;
        m_isPlaying = false;
        m_isPaused = false;
        auto scenes = m_scenes;
        for (auto& scene : scenes)
        {
            if (scene)
            {
                scene->EndPlay();
            }
        }
        for (auto& subsystem : m_subsystems)
        {
            subsystem->OnEndPlay();
        }
        EndSimulate();
    }

    void World::BeginSimulate()
    {
        if (m_isSimulating)
            return;
        m_isSimulating = true;
        for (auto& simulate : m_simulateManager.GetSimulates())
        {
            simulate->BeginSimulate();
        }
        m_physicsWorld2D->BeginSimulate();
        m_physicsWorld3D->BeginSimulate();
    }
    void World::EndSimulate()
    {
        if (!m_isSimulating)
            return;
        m_isSimulating = false;
        for (auto& simulate : m_simulateManager.GetSimulates())
        {
            simulate->EndSimulate();
        }
        m_physicsWorld2D->EndSimulate();
        m_physicsWorld3D->EndSimulate();
    }

    void World::CameraFocusNode(Node* node)
    {

    }

    void World::BeginInputFrame()
    {
        if (m_isPlaying && m_inputContext)
            m_inputContext->BeginFrame();
    }

    void World::ProcessInputEvent(const uinput::InputEvent& e)
    {
        if (m_isPlaying && m_inputContext)
            m_inputContext->ProcessEvent(e);
    }

    void World::Tick(float dt)
    {
        if (!m_isPaused)
        {
            m_ticker += dt;
        }
        m_totalTime += dt;

        m_gizmosManager.Draw();

        if (m_isPlaying && !m_isPaused)
        {
            for (auto& scene : m_scenes)
            {
                if (scene)
                {
                    scene->Tick(m_ticker);
                }
            }
        }
        if ((m_isPlaying && !m_isPaused) || m_isSimulating)
        {
            m_physicsWorld2D->Tick(dt);
            m_physicsWorld3D->StepSimulate(dt);
        }
        if (m_isSimulating)
        {
            m_simulateManager.SimulateTick(dt);
        }

        // Extraction phase: runs unconditionally every frame (play or not), after all
        // node ticks/tools/gizmos have mutated state. Drains the proxy-update list.
        ResolveDirtyRenderStates();
    }

    bool World::IsSelectedNode(const ObjectPtr<Node>& node) const
    {
        return std::ranges::any_of(m_selection.GetSelection(), [&](auto& i){ return i == node; });
    }
    ObjectPtr<Node> World::FindNodeByName(string_view name, bool includeInactive) const
    {
        for (auto& scene : m_scenes)
        {
            if (auto node = scene->FindNodeByName(name))
            {
                return node;
            }
        }
        return {};
    }
    WorldSubsystem* World::GetSubsystem(Type* type) const
    {
        for (auto& subsystem : m_subsystems)
        {
            if (subsystem->GetType() == type)
            {
                return subsystem.get();
            }
        }
        return {};
    }


    ObjectPtr<CameraComponent> World::GetCurrentCamera()
    {
        return GetCameraManager().GetMainCamera();
    }
    void World::SetFocusScene(ObjectPtr<NodeCollection> scene)
    {
        m_focusScene = scene;
        SyncRenderDebugName();
    }

    void World::SyncRenderDebugName()
    {
        // The render thread must never read m_focusScene directly (game-thread state),
        // so the display name is pushed to the render scene through the update queue.
        if (!m_renderScene)
            return;
        Application::GetRenderThread()->EnqueueUpdate_AnyThread(
            [scene = m_renderScene, name = GetWorldName()](gfx::GFXResourceRegistry*)
            {
                scene->SetDebugName(name);
            });
    }

    bool World::ChangeScene(RCPtr<NodeCollection> scene, bool clearResidentScene)
    {
        if (!scene || scene->GetWorld() || std::ranges::contains(m_scenes, scene)) return false;
        UnloadAllScene(clearResidentScene);
        if (m_scenes.empty()) InitializeResidentScene();
        LoadScene(scene);
        SetFocusScene(scene.Weak());
        return true;
    }

    void World::LoadScene(RCPtr<NodeCollection> scene)
    {
        if (!scene || scene->GetWorld() || std::ranges::contains(m_scenes, scene)) return;
        m_scenes.push_back(scene);
        this->OnSceneLoading(scene.Weak());
        scene->BeginScene(this);
        if (m_isPlaying) scene->BeginPlay();
        SyncRenderDebugName();
    }

    void World::UnloadScene(RCPtr<NodeCollection> scene)
    {
        const auto it = std::ranges::find(m_scenes, scene);
        if (it == m_scenes.end())
        {
            return;
        }
        if (it == m_scenes.begin())
        {
            if (m_scenes.size() > 1) return;
            OnUnloadingResidentScene(scene.Weak());
        }
        else
        {
            if (m_focusScene == scene)
            {
                m_focusScene = GetResidentScene();
            }
        }
        OnSceneUnloading(scene.Weak());
        if (m_isPlaying) scene->EndPlay();
        scene->EndScene();
        std::erase(m_scenes, scene);
        SyncRenderDebugName();
        DestroyObject(scene);
    }

    void World::InitializeResidentScene()
    {
        auto scene = NewObject<Scene>();
        scene->SetName("ResidentScene");

        LoadScene(scene);
        OnLoadingResidentScene(scene.Weak());
    }

    void World::UnloadAllScene(bool unloadResidentScene)
    {
        auto scenes = m_scenes;
        const size_t keep = unloadResidentScene ? 0 : 1;
        for (size_t index = scenes.size(); index > keep; --index)
            UnloadScene(scenes[index - 1]);
    }

    void World::OnLoadingResidentScene(ObjectPtr<NodeCollection> scene)
    {
    }
    void World::OnUnloadingResidentScene(ObjectPtr<NodeCollection> scene)
    {
    }
    void World::AddRenderObject(const rendering::RenderObjectProxy_sp& ro)
    {
        if (!m_renderScene || !ro)
            return;
        Application::GetRenderThread()->EnqueueUpdate_AnyThread(
            [scene = m_renderScene, p = ro](gfx::GFXResourceRegistry*)
            {
                scene->AddProxy(std::move(p));
            });
    }
    void World::RemoveRenderObject(const rendering::RenderObjectProxy_sp& ro)
    {
        if (!m_renderScene || !ro)
            return;
        Application::GetRenderThread()->EnqueueUpdate_AnyThread(
            [scene = m_renderScene, p = ro](gfx::GFXResourceRegistry*)
            {
                scene->RemoveProxy(p);
            });
    }
    void World::RegisterProxy(RenderComponent* comp)
    {
        if (!m_renderScene || !comp)
            return;
        // Build the proxy from the component and store it back on the component.
        auto proxy = comp->CreateSceneProxy();
        comp->m_proxy = proxy;
        if (!proxy)
            return;

        Application::GetRenderThread()->EnqueueUpdate_AnyThread(
            [scene = m_renderScene, p = std::move(proxy)](gfx::GFXResourceRegistry*)
            {
                scene->AddProxy(std::move(p));
            });
    }
    void World::UnregisterProxy(RenderComponent* comp)
    {
        if (!comp || !comp->m_proxy)
            return;
        auto proxy = std::move(comp->m_proxy);
        comp->m_proxy.reset();
        if (!m_renderScene)
            return;

        Application::GetRenderThread()->EnqueueUpdate_AnyThread(
            [scene = m_renderScene, p = std::move(proxy)](gfx::GFXResourceRegistry*)
            {
                scene->RemoveProxy(p);
            });
    }
    void World::UpdateSceneView(const SPtr<SceneViewProxy>& view, SceneViewData data)
    {
        if (!m_renderScene || !view)
            return;
        // Submission API: game thread only. The view proxy is kept alive by the
        // render scene; the captured SPtr keeps it alive until the update runs.
        Application::GetRenderThread()->EnqueueUpdate_AnyThread(
            [view, data = std::move(data)](gfx::GFXResourceRegistry*) mutable
            {
                view->SetData(std::move(data));
            });
    }
    void World::TeardownRenderScene()
    {
        if (!m_renderScene)
            return;

        // A frame may still be in flight reading this world's render scene; drain the
        // render thread before transferring ownership to the destroy queue.
        if (auto* rt = Application::GetRenderThread())
            rt->DrainQueue_AnyThread();

        // Having m_renderScene means the World is running with a render thread.
        // Headless worlds do not create RenderScene and return above.
        // Use the destroy queue so the scene is destroyed after previously queued proxy updates.
        Application::GetRenderThread()->EnqueueDestroy_AnyThread(
            [scene = std::move(m_renderScene)](gfx::GFXResourceRegistry*)
            {
                scene->Destroy();
            });
    }

    void World::MarkRenderStateDirty(RenderComponent* comp)
    {
        // Dedup is guaranteed by RenderComponent::m_renderStateDirty (set before this
        // is called), so a plain push_back never produces duplicates.
        m_dirtyRenderComponents.push_back(ObjectPtr<RenderComponent>::FromHandle(comp->GetObjectHandle()));
    }


    void World::ResolveDirtyRenderStates()
    {
        // Push the world-level time snapshot to the render scene every frame (it changes
        // each tick), so renderers read it from the render thread instead of live World.
        if (m_renderScene)
        {
            Application::GetRenderThread()->EnqueueUpdate_AnyThread(
                [scene = m_renderScene, totalTime = m_totalTime, deltaTime = m_ticker.deltatime](gfx::GFXResourceRegistry*)
                {
                    scene->SetTime(totalTime, deltaTime);
                });
        }

        if (m_dirtyRenderComponents.empty())
            return;
        // Move out so a ResolveRenderStateDirty() that re-marks dirty re-registers into a fresh
        // list (processed next frame) rather than mutating the one we iterate.
        auto pending = std::move(m_dirtyRenderComponents);
        m_dirtyRenderComponents.clear();
        for (auto& comp : pending)
        {
            if (!comp)
                continue;
            comp->m_renderStateDirty = false;
            comp->ResolveRenderStateDirty();
        }
    }

    void World::OnWorldBegin()
    {
        m_worldBegun = true;
        if (!m_renderScene)
        {
            m_renderScene = std::make_unique<RenderScene>();
        }
        m_gizmosManager.Initialize();
        if (m_scenes.empty())
        {
            InitializeResidentScene();
        }
        m_focusScene = GetResidentScene();

        m_physicsWorld2D = new PhysicsWorld2D;
        m_physicsWorld3D = new PhysicsWorld3D;

        for (auto& item : SubsystemManager::GetAllSubsystems())
        {
            if (item->IsSubclassOf(cltypeof<WorldSubsystem>()))
            {
                auto subsystem = sptr_cast<WorldSubsystem>(item->CreateSharedInstance({}));
                assert(subsystem);

                subsystem->m_world = this;
                subsystem->OnInitializing();
                m_subsystems.push_back(subsystem);
            }
        }
        for (auto& subsystem : m_subsystems)
        {
            subsystem->OnInitialized();
        }
    }

    void World::OnWorldEnd()
    {
        if (m_isPlaying) EndPlay();
        for (auto& subsystem : m_subsystems)
        {
            subsystem->OnTerminate();
        }
        m_subsystems.clear();

        UnloadAllScene();
        for (const auto& i : m_deferredDestroyedQueue)
        {
            DestroyObject(i);
        }
        m_deferredDestroyedQueue.clear();

        delete m_physicsWorld2D;
        m_physicsWorld2D = nullptr;

        delete m_physicsWorld3D;
        m_physicsWorld3D = nullptr;

        TeardownRenderScene();

        // Synchronous unload: drain proxy removals / RenderScene destroy, then wait for GPU idle.
        if (auto* rt = Application::GetRenderThread())
            rt->DrainQueue_AnyThread();

        m_worldEnded = true;
    }

    void World::OnSceneLoading(ObjectPtr<NodeCollection> scene)
    {
    }

    void World::OnSceneUnloading(ObjectPtr<NodeCollection> scene)
    {
    }

} // namespace pulsar
