#include "Components/SkinnedMeshRendererComponent.h"
#include "TransformUtil.h"

#include "AssetManager.h"
#include <Pulsar/Application.h>
#include <Pulsar/Logger.h>
#include <Pulsar/Rendering/MaterialProxy.h>
#include <Pulsar/Rendering/MeshProxy.h>
#include <Pulsar/Rendering/RenderThread.h>
#include <Pulsar/Rendering/ShaderConfig.h>
#include <gfx/GFXBuffer.h>
#include <gfx/GFXResourceRegistry.h>

namespace pulsar
{
    // -----------------------------------------------------------------------
    // SkinnedMeshRenderObject
    // -----------------------------------------------------------------------
    static gfx::GFXDescriptorSetLayout_wp SkinnedMeshDescriptorSetLayout;

    namespace
    {
        // Game thread: resolve material assets to render proxies, falling back
        // to the Error material for null / invalid entries.
        array_list<std::shared_ptr<MaterialProxy>> ResolveMaterialProxies(const array_list<ObjectPtr<Material>>& materials)
        {
            array_list<std::shared_ptr<MaterialProxy>> result;
            result.reserve(materials.size());
            for (auto mat : materials)
            {
                if (!mat || !mat->GetShader() || !mat->EnsureGPUResource())
                    mat = AssetManager::Get()->LoadAsset<Material>("Pulsar/Materials/Error");
                if (!mat || !mat->GetShader() || !mat->EnsureGPUResource())
                {
                    result.push_back(nullptr); // no valid material even after fallback
                    continue;
                }
                result.push_back(mat->GetRenderProxy());
            }
            return result;
        }
    }

    class SkinnedMeshRenderObject final : public rendering::RenderObjectProxy
    {
    public:
        array_list<rendering::MeshBatch> m_batches;
        std::shared_ptr<rendering::MeshProxy> m_meshProxy;
        array_list<std::shared_ptr<MaterialProxy>> m_materialProxies;
        array_list<int32_t>           m_priorities;

        // set2 binding1: SkinnedRenderObjectData (BoneMatrices)
        gfx::GFXBufferPtr             m_skinningBuffer;

        gfx::GFXDescriptorSetPtr      m_descriptorSet;
        gfx::GFXDescriptorSetLayoutPtr m_descriptorSetLayout;

        SkinnedMeshRenderObject* SetMeshProxy(std::shared_ptr<rendering::MeshProxy> mesh)
        {
            m_meshProxy = std::move(mesh);
            return this;
        }
        SkinnedMeshRenderObject* SetMaterialProxies(const array_list<std::shared_ptr<MaterialProxy>>& mats, const array_list<int32_t>& priorities)
        {
            m_materialProxies = mats;
            m_priorities = priorities;
            return this;
        }

        // Animator 调用：将骨骼矩阵写入 GPU UBO
        void UploadBoneMatrices(const array_list<Matrix4f>& boneMatrices)
        {
            if (!m_skinningBuffer) return;

            SkinnedRenderObjectData data{};
            const size_t count = std::min(boneMatrices.size(), (size_t)SKINNEDMESH_MAX_BONES);
            for (size_t i = 0; i < count; ++i)
                data.BoneMatrices[i] = boneMatrices[i];

            m_skinningBuffer->Update(&data);
        }

        void SubmitChange();
        void OnEnterScene() override;
        void OnLeaveScene() override
        {
            m_descriptorSet.reset();
            m_descriptorSetLayout.reset();
            m_skinningBuffer.reset();
        }

        void OnChangedTransform() override
        {
            for (auto& batch : m_batches)
                batch.IsReverseCulling = IsDeterminantNegative();
        }

        array_list<rendering::MeshBatch> GetMeshBatches() override { return m_batches; }
        std::string GetVariantFeature() const override { return "RENDERER_SKINNEDMESH"; }
    };

    void SkinnedMeshRenderObject::OnEnterScene()
    {
        // set2 layout: binding1=SkinnedRenderObjectData
        if (SkinnedMeshDescriptorSetLayout.expired())
        {
            gfx::GFXDescriptorLayoutDesc binding{
                gfx::GFXDescriptorType::ConstantBuffer, gfx::GFXGpuProgramStageFlags::VertexFragment,
                kRenderingDescriptorBinding_SkinningData, kRenderingDescriptorSpace_PerRenderObject};
            m_descriptorSetLayout = Application::GetGfxApp()->GetResourceRegistry()->GetOrCreateDescriptorSetLayout({ binding });
            SkinnedMeshDescriptorSetLayout = m_descriptorSetLayout;
        }
        else
        {
            m_descriptorSetLayout = SkinnedMeshDescriptorSetLayout.lock();
        }

        // binding1: SkinnedRenderObjectData（初始化为单位矩阵）
        {
            gfx::GFXBufferDesc desc{};
            desc.Usage       = gfx::GFXBufferUsage::ConstantBuffer;
            desc.StorageType = gfx::GFXBufferMemoryPosition::DeviceLocal;
            desc.BufferSize  = sizeof(SkinnedRenderObjectData);
            desc.ElementSize = sizeof(SkinnedRenderObjectData);
            m_skinningBuffer = Application::GetGfxApp()->GetResourceRegistry()->CreateBuffer(desc);

            // 默认骨骼矩阵全部为单位矩阵（静止姿势）
            SkinnedRenderObjectData defaultData{};
            for (auto& mat : defaultData.BoneMatrices)
                mat = Matrix4f(1);
            m_skinningBuffer->Update(&defaultData);
        }

        m_descriptorSet = m_descriptorSetLayout->AllocateSet();
        if (auto* buffer = m_skinningBuffer.get())
        {
            m_descriptorSet->AddDescriptor("SkinningData", kRenderingDescriptorBinding_SkinningData)
                           ->SetConstantBuffer(buffer);
        }
        m_descriptorSet->Submit();

        SubmitChange();
    }

    void SkinnedMeshRenderObject::SubmitChange()
    {
        m_batches.clear();
        if (!m_meshProxy) return;

        // This object only ever sees proxies; GPU resources were ensured by the
        // component on the game thread.
        const auto& vertBuffers = m_meshProxy->GetVertexBuffers();
        const auto& indexBuffers = m_meshProxy->GetIndexBuffers();

        for (int matIndex = 0; matIndex < (int)m_materialProxies.size(); ++matIndex)
        {
            auto& batch = m_batches.emplace_back();
            batch.State.Topology  = gfx::GFXPrimitiveTopology::TriangleList;
            batch.State.VertexLayouts = {SkinnedMesh::StaticGetVertexLayout()};
            batch.IsUsedIndices   = true;
            batch.IsCastShadow    = true;
            batch.Material        = nullptr;
            batch.Priority        = (matIndex < (int)m_priorities.size()) ? m_priorities.at(matIndex) : 0;

            auto& matProxy = m_materialProxies.at(matIndex);
            if (!matProxy)
            {
                // no valid material even after the component-side fallback
                m_batches.pop_back();
                continue;
            }
            batch.Material = matProxy;

            batch.VariantFeature      = GetVariantFeature();
            batch.RenderObjectIndex   = m_renderObjectIndex;
            batch.ExtraDescriptorSet  = m_descriptorSet;
            batch.DescriptorSetLayout = m_descriptorSetLayout;

            if (matIndex < (int)vertBuffers.size())
            {
                auto& element         = batch.Elements.emplace_back();
                element.Vertex        = vertBuffers[matIndex];
                element.Indices       = indexBuffers[matIndex];
                // PerRenderObject data is in global dynamic UBO
            }
        }
    }

    // -----------------------------------------------------------------------
    // SkinnedMeshRendererComponent
    // -----------------------------------------------------------------------
    SkinnedMeshRendererComponent::SkinnedMeshRendererComponent()
    {
        m_canDrawGizmo = true;
        init_sptr_member(m_materials);
        init_sptr_member(m_priorities);
    }

    SPtr<rendering::SceneProxy> SkinnedMeshRendererComponent::CreateSceneProxy()
    {
        auto ro = mksptr(new SkinnedMeshRenderObject());
        if (m_skinnedMesh)
        {
            m_skinnedMesh->EnsureGPUResource();
            ro->SetMeshProxy(m_skinnedMesh->GetMeshProxy())
              ->SetMaterialProxies(ResolveMaterialProxies(*m_materials), *m_priorities);
            // batches are built on the render thread (OnEnterScene -> SubmitChange),
            // after the queued mesh-proxy Init has drained.
        }
        return ro;
    }

    void SkinnedMeshRendererComponent::BeginComponent()
    {
        base::BeginComponent();
        m_renderObject = sptr_static_cast<SkinnedMeshRenderObject>(m_proxy);
        ResizeMaterials(m_materials->size());
        RebuildBoneReferences();
        OnTransformChanged();
    }

    void SkinnedMeshRendererComponent::EndComponent()
    {
        m_renderObject.reset();
        base::EndComponent();
    }

    void SkinnedMeshRendererComponent::UpdateSkinningMatrices()
    {
        if (!m_skinnedMesh || !m_skinnedMesh->GetSkeleton()) return;

        const auto& skeletonBones = m_skinnedMesh->GetSkeleton()->GetBones();
        if (skeletonBones.empty()) return;
        if (!m_bones || m_bones->size() != skeletonBones.size()) return;

        const int rootBoneIndex = m_skinnedMesh->GetSkeleton()->GetRootBoneIndex();
        if (rootBoneIndex < 0 || rootBoneIndex >= (int)m_bones->size() || !m_bones->at(rootBoneIndex))
            return;

        static bool s_loggedSkinningDebug = false;
        static bool s_loggedSkinMatrices = false;
        if (!s_loggedSkinningDebug)
        {
            for (int i = 0; i < (int)skeletonBones.size() && i < 4; ++i)
            {
                auto boneTransform = m_bones->at(i);
                Logger::Log(
                    "SkinnedMeshRendererComponent::UpdateSkinningMatrices bone bind debug - bone=" + skeletonBones[i].Name +
                    ", path=" + skeletonBones[i].Path +
                    ", parent=" + std::to_string(skeletonBones[i].ParentIndex) +
                    ", resolved=" + string(boneTransform ? boneTransform->GetNode()->GetName() : "<null>") +
                    ", invBindT=(" + std::to_string(skeletonBones[i].InverseBindMatrix[3][0]) + "," + std::to_string(skeletonBones[i].InverseBindMatrix[3][1]) + "," + std::to_string(skeletonBones[i].InverseBindMatrix[3][2]) + ")",
                    LogLevel::Warning);
            }
            s_loggedSkinningDebug = true;
        }

        // Use mesh node (this renderer's node) as the reference space for skinning
        const Matrix4f meshWorldInv = jmath::Inverse(GetNode()->GetTransform()->GetLocalToWorldMatrix());
        Matrix4f meshToRootTransform = Matrix4f(1.f);
        if (m_root)
        {
            const Matrix4f rootWorld = m_root->GetLocalToWorldMatrix();
            meshToRootTransform = jmath::Inverse(rootWorld) * GetNode()->GetTransform()->GetLocalToWorldMatrix();
        }

        array_list<Matrix4f> boneMatrices(skeletonBones.size(), Matrix4f(1.f));
        for (int i = 0; i < (int)skeletonBones.size(); ++i)
        {
            auto boneTransform = m_bones->at(i);
            if (!boneTransform) continue;

            const Matrix4f boneModelMatrix = meshWorldInv * boneTransform->GetLocalToWorldMatrix();
            boneMatrices[i] = boneModelMatrix * skeletonBones[i].InverseBindMatrix * meshToRootTransform;

            if (i < 4 && !s_loggedSkinMatrices)
            {
                const auto& finalMat = boneMatrices[i];
                const float diag0 = finalMat[0][0];
                const float diag1 = finalMat[1][1];
                const float diag2 = finalMat[2][2];
                const float offDiag =
                    std::abs(finalMat[0][1]) + std::abs(finalMat[0][2]) +
                    std::abs(finalMat[1][0]) + std::abs(finalMat[1][2]) +
                    std::abs(finalMat[2][0]) + std::abs(finalMat[2][1]);
                const float translationAbs =
                    std::abs(finalMat[3][0]) + std::abs(finalMat[3][1]) + std::abs(finalMat[3][2]);
                const bool nearIdentity =
                    std::abs(diag0 - 1.f) < 0.05f &&
                    std::abs(diag1 - 1.f) < 0.05f &&
                    std::abs(diag2 - 1.f) < 0.05f &&
                    offDiag < 0.05f &&
                    translationAbs < 0.05f;

                Logger::Log(
                    "SkinnedMeshRendererComponent::UpdateSkinningMatrices skin matrix debug - bone=" + skeletonBones[i].Name +
                    ", modelT=(" + std::to_string(boneModelMatrix[3][0]) + "," + std::to_string(boneModelMatrix[3][1]) + "," + std::to_string(boneModelMatrix[3][2]) + ")" +
                    ", finalT=(" + std::to_string(finalMat[3][0]) + "," + std::to_string(finalMat[3][1]) + "," + std::to_string(finalMat[3][2]) + ")" +
                    ", diag=(" + std::to_string(diag0) + "," + std::to_string(diag1) + "," + std::to_string(diag2) + ")" +
                    ", offDiagSum=" + std::to_string(offDiag) +
                    ", nearIdentity=" + string(nearIdentity ? "true" : "false"),
                    LogLevel::Warning);
                if (i == std::min(3, (int)skeletonBones.size() - 1))
                {
                    s_loggedSkinMatrices = true;
                }
            }
        }

        UpdateBoneMatrices(boneMatrices);
    }

    void SkinnedMeshRendererComponent::OnTick(Ticker ticker)
    {
        base::OnTick(ticker);
        UpdateSkinningMatrices();
    }

    void SkinnedMeshRendererComponent::PostEditChange(FieldInfo* info)
    {
        base::PostEditChange(info);
        if (info->GetName() == NAMEOF(m_skinnedMesh))
        {
            SetSkinnedMesh(m_skinnedMesh);
        }
        else if (info->GetName() == NAMEOF(m_materials))
        {
            if (m_materialsSize != m_materials->size())
                ResizeMaterials(m_materials->size());
            OnMaterialChanged();
        }
        else if (info->GetName() == NAMEOF(m_root))
        {
            RebuildBoneReferences();
        }
        else if (info->GetName() == NAMEOF(m_bones))
        {
            RebuildBoneReferences();
        }
    }

    void SkinnedMeshRendererComponent::OnDrawGizmo(GizmoPainter* painter, bool selected)
    {
        base::OnDrawGizmo(painter, selected);

        if (!selected) return;

        if (!m_skinnedMesh || !m_skinnedMesh->GetSkeleton()) return;

        const auto& bones = m_skinnedMesh->GetSkeleton()->GetBones();
        if (bones.empty()) return;

        // Ensure bone references are up-to-date before drawing
        if (m_root && m_bones)
        {
            bool needRebuild = false;
            if (m_bones->size() != bones.size())
            {
                needRebuild = true;
            }
            else
            {
                for (int i = 0; i < (int)m_bones->size(); ++i)
                {
                    if (!m_bones->at(i) || !m_bones->at(i).IsValid())
                    {
                        needRebuild = true;
                        break;
                    }
                }
            }
            if (needRebuild)
            {
                Logger::Log("SkinnedMeshRendererComponent::OnDrawGizmo - Rebuilding bone references for '" + GetNode()->GetName() + "'", LogLevel::Warning);
                RebuildBoneReferences();
            }
        }

        // Editor mode: update skinning matrices every frame so mesh deforms when bones are rotated
        UpdateSkinningMatrices();

            painter->Context.LineTint = selected
                ? Color4f{0.2f, 1.f, 0.4f, 1.f}
                : Color4f{0.2f, 0.6f, 1.f, 0.8f};
            painter->Context.LineModelMatrix = Matrix4f(1.f);

        const bool hasBoneRefs = m_root
            && m_bones
            && m_bones->size() == bones.size();

        auto getBoneWorldPos = [&](int i) -> Vector3f
        {
            if (hasBoneRefs)
            {
                auto boneTransform = m_bones->at(i);
                if (boneTransform)
                {
                    const Matrix4f& wm = boneTransform->GetLocalToWorldMatrix();
                    return { wm[3][0], wm[3][1], wm[3][2] };
                }
            }

            // Fallback：bind pose 世界位置（相对 Skeleton 显式记录的根骨骼；若缺失则退回场景根）
            Matrix4f bindMat = jmath::Inverse(bones[i].InverseBindMatrix);
            const Matrix4f& rootWorld = m_root
                ? m_root->GetLocalToWorldMatrix()
                : GetNode()->GetTransform()->GetLocalToWorldMatrix();
            Vector4f wp = rootWorld * Vector4f(bindMat[3][0], bindMat[3][1], bindMat[3][2], 1.f);
            return { wp.x, wp.y, wp.z };
        };

        for (int i = 0; i < (int)bones.size(); ++i)
        {
            int parentIdx = bones[i].ParentIndex;
            Vector3f bonePos = getBoneWorldPos(i);

            const Color4b jointColor = hasBoneRefs
                ? (selected ? Color4b{ 120, 255, 170, 255 } : Color4b{ 90, 220, 255, 220 })
                : (selected ? Color4b{ 255, 220, 120, 255 } : Color4b{ 180, 210, 255, 200 });
            const Color4b connectorColor = hasBoneRefs
                ? (selected ? Color4b{ 120, 255, 170, 255 } : Color4b{ 90, 220, 255, 220 })
                : (selected ? Color4b{ 255, 220, 120, 255 } : Color4b{ 180, 210, 255, 200 });

            const float jointRadius = 0.01f;

            if (parentIdx >= 0)
            {
                Vector3f parentPos = getBoneWorldPos(parentIdx);
                Vector3f axis = bonePos - parentPos;
                float boneLen = Magnitude(axis);
                if (boneLen > 0.0001f)
                {
                    Vector3f dir = axis / boneLen;
                    float clampedRadius = std::min(jointRadius, boneLen * 0.2f);
                    Vector3f start = parentPos + dir * clampedRadius;
                    Vector3f end = bonePos - dir * clampedRadius;

                    Vector3f basisHint = fabsf(dir.y) < 0.95f ? Vector3f{0.f, 1.f, 0.f} : Vector3f{1.f, 0.f, 0.f};
                    Vector3f sideA = Normalize(Cross(dir, basisHint));
                    Vector3f sideB = Normalize(Cross(dir, sideA));
                    float baseRadius = std::min(jointRadius * 0.8f, boneLen * 0.16f);
                    float tipRadius = std::min(jointRadius * 0.28f, boneLen * 0.06f);

                    Vector3f startA = start + sideA * baseRadius;
                    Vector3f startB = start - sideA * baseRadius;
                    Vector3f startC = start + sideB * baseRadius;
                    Vector3f startD = start - sideB * baseRadius;
                    Vector3f endA = end + sideA * tipRadius;
                    Vector3f endB = end - sideA * tipRadius;
                    Vector3f endC = end + sideB * tipRadius;
                    Vector3f endD = end - sideB * tipRadius;

                    auto drawBoneEdge = [&](const Vector3f& p0, const Vector3f& p1)
                    {
                        StaticMeshVertex a{}, b{};
                        a.Position = p0;
                        b.Position = p1;
                        a.Color = b.Color = connectorColor;
                        painter->DrawLine(a, b);
                    };

                    drawBoneEdge(startA, endA);
                    drawBoneEdge(startB, endB);
                    drawBoneEdge(startC, endC);
                    drawBoneEdge(startD, endD);
                    drawBoneEdge(startA, startC);
                    drawBoneEdge(startC, startB);
                    drawBoneEdge(startB, startD);
                    drawBoneEdge(startD, startA);
                    drawBoneEdge(endA, endC);
                    drawBoneEdge(endC, endB);
                    drawBoneEdge(endB, endD);
                    drawBoneEdge(endD, endA);
                }
            }

            Matrix4f jointMatrix{1};
            transutil::NewScale(jointMatrix, Vector3f{jointRadius, jointRadius, jointRadius});
            transutil::NewTranslate(jointMatrix, bonePos);
            painter->DrawWireSphere(jointMatrix, jointColor);
        }
    }

    void SkinnedMeshRendererComponent::SetSkinnedMesh(const ObjectPtr<SkinnedMesh>& mesh)
    {
        m_skinnedMesh = mesh;
        RebuildBoneReferences();
        OnMeshChanged();
    }

    void SkinnedMeshRendererComponent::SetRoot(SceneObjectPtr<TransformComponent> root)
    {
        m_root = std::move(root);
        RebuildBoneReferences();
    }

    void SkinnedMeshRendererComponent::UpdateBoneMatrices(const array_list<Matrix4f>& boneMatrices)
    {
        if (m_renderObject)
            m_renderObject->UploadBoneMatrices(boneMatrices);
    }

    ObjectPtr<Material> SkinnedMeshRendererComponent::GetMaterial(int index) const
    {
        return m_materials->at(index);
    }

    void SkinnedMeshRendererComponent::SetMaterial(int index, ObjectPtr<Material> material)
    {
        if (index >= (int)m_materials->size()) return;
        m_materials->at(index) = std::move(material);
        OnMaterialChanged();
    }

    size_t SkinnedMeshRendererComponent::AddMaterial(ObjectPtr<Material> material)
    {
        ResizeMaterials(m_materials->size() + 1);
        if (material) SetMaterial((int)m_materialsSize - 1, material);
        return m_materialsSize - 1;
    }

    void SkinnedMeshRendererComponent::GetSubscribeObserverHandles(array_list<ObjectHandle>& out)
    {
        base::GetSubscribeObserverHandles(out);
        out.push_back(m_skinnedMesh.GetHandle());
        for (auto& mat : *m_materials)
        {
            if (mat) out.push_back(mat.GetHandle());
        }
    }

    void SkinnedMeshRendererComponent::OnNotifyObserver(ObjectHandle inDependency, DependencyObjectState msg)
    {
        base::OnNotifyObserver(inDependency, msg);
    }

    void SkinnedMeshRendererComponent::ResizeMaterials(size_t size)
    {
        m_materialsSize = size;
        m_materials->resize(size);
        RebuildObserver();
    }

    void SkinnedMeshRendererComponent::OnTransformChanged()
    {
        base::OnTransformChanged();
        if (m_renderObject)
            m_renderObject->SetTransform(GetNode()->GetTransform()->GetLocalToWorldMatrix());
        // Ensure skinning matrices stay correct when the renderer node is moved in editor
        UpdateSkinningMatrices();
    }

    void SkinnedMeshRendererComponent::OnMeshChanged()
    {
        if (m_skinnedMesh && m_skinnedMesh->GetMaterialCount() > m_materials->size())
        {
            ResizeMaterials(m_skinnedMesh->GetMaterialCount());
            OnMaterialChanged();
        }
        if (m_renderObject)
        {
            std::shared_ptr<rendering::MeshProxy> meshProxy;
            if (m_skinnedMesh)
            {
                m_skinnedMesh->EnsureGPUResource();
                meshProxy = m_skinnedMesh->GetMeshProxy();
            }
            // FIFO: the mesh proxy Init queued by EnsureGPUResource runs first.
            auto ro = m_renderObject;
            Application::GetRenderThread()->EnqueueUpdate_AnyThread(
                [ro, meshProxy = std::move(meshProxy)](gfx::GFXResourceRegistry*) mutable
                {
                    ro->SetMeshProxy(std::move(meshProxy))->SubmitChange();
                });
        }
        RebuildObserver();
    }

    void SkinnedMeshRendererComponent::OnMaterialChanged()
    {
        if (m_renderObject)
        {
            auto ro = m_renderObject;
            auto materialProxies = ResolveMaterialProxies(*m_materials);
            auto priorities = *m_priorities;
            Application::GetRenderThread()->EnqueueUpdate_AnyThread(
                [ro, materialProxies = std::move(materialProxies), priorities = std::move(priorities)](gfx::GFXResourceRegistry*) mutable
                {
                    ro->SetMaterialProxies(materialProxies, priorities)->SubmitChange();
                });
        }
        RebuildObserver();
    }

    void SkinnedMeshRendererComponent::RebuildBoneReferences()
    {
        if (!m_bones)
        {
            m_bones = mksptr(new List<SceneObjectPtr<TransformComponent>>);
        }
        m_bones->clear();

        if (!m_root || !m_skinnedMesh || !m_skinnedMesh->GetSkeleton())
            return;

        const auto& skeletonBones = m_skinnedMesh->GetSkeleton()->GetBones();
        m_bones->resize(skeletonBones.size());

        auto sceneRoot = m_root;
        const int rootBoneIndex = m_skinnedMesh->GetSkeleton()->GetRootBoneIndex();

        int unresolvedCount = 0;
        string logDetail;
        for (int i = 0; i < (int)skeletonBones.size(); ++i)
        {
            const auto& bone = skeletonBones[i];
            SceneObjectPtr<TransformComponent> resolvedBone;
            if (sceneRoot)
            {
                if (i == rootBoneIndex)
                {
                    resolvedBone = sceneRoot; // root bone is m_root itself
                }
                else if (!bone.Path.empty())
                {
                    resolvedBone = SceneObjectPtr<TransformComponent>(sceneRoot->FindByPath(bone.Path));
                    if (!resolvedBone)
                    {
                        resolvedBone = SceneObjectPtr<TransformComponent>(sceneRoot->FindByName(bone.Name));
                        if (resolvedBone)
                        {
                            logDetail += "[" + bone.Name + "] FindByPath('" + bone.Path + "') failed, fallback FindByName succeeded; ";
                        }
                        else
                        {
                            logDetail += "[" + bone.Name + "] FindByPath('" + bone.Path + "') && FindByName both failed; ";
                        }
                    }
                }
                else
                {
                    resolvedBone = SceneObjectPtr<TransformComponent>(sceneRoot->FindByName(bone.Name));
                    if (!resolvedBone)
                    {
                        logDetail += "[" + bone.Name + "] FindByName failed (no path); ";
                    }
                }
            }
            if (!resolvedBone)
                ++unresolvedCount;
            m_bones->at(i) = resolvedBone;
        }

        if (unresolvedCount > 0)
        {
            Logger::Log(
                "SkinnedMeshRendererComponent::RebuildBoneReferences - " +
                std::to_string(unresolvedCount) + "/" + std::to_string(skeletonBones.size()) +
                " bones unresolved under root '" + sceneRoot->GetNode()->GetName() + "' | details: " + logDetail,
                LogLevel::Warning);
        }
    }

    void SkinnedMeshRendererComponent::CollectObjectReferences(array_list<ObjectHandle>& references) const
    {
        base::CollectObjectReferences(references);
        if (m_skinnedMesh)
        {
            references.push_back(m_skinnedMesh.GetHandle());
        }
        if (m_materials)
        {
            for (auto& mat : *m_materials)
            {
                if (mat)
                {
                    references.push_back(mat.GetHandle());
                }
            }
        }
    }

} // namespace pulsar
