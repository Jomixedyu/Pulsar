#pragma once

#include <Pulsar/IconsForkAwesome.h>
#include <Pulsar/Assets/SkinnedMesh.h>
#include "RenderComponent.h"
#include <Pulsar/Node.h>
#include <Pulsar/Assets/Material.h>

namespace pulsar
{
    class SkinnedMeshRenderObject;

    class SkinnedMeshRendererComponent : public RenderComponent
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::SkinnedMeshRendererComponent, RenderComponent);
        CORELIB_CLASS_ATTR(new CategoryAttribute("Renderer"), new ComponentIconAttribute(ICON_FK_CUBES));
    public:
        SkinnedMeshRendererComponent();

        SPtr<rendering::SceneProxy> CreateSceneProxy() override;

        void BeginComponent() override;
        void EndComponent() override;
        void OnTick(Ticker ticker) override;

        void PostEditChange(FieldInfo* info) override;
        void OnDrawGizmo(GizmoPainter* painter, bool selected) override;

        void SetSkinnedMesh(const ObjectPtr<SkinnedMesh>& mesh);
        ObjectPtr<SkinnedMesh> GetSkinnedMesh() const { return m_skinnedMesh; }

        void SetRoot(SceneObjectPtr<TransformComponent> root);
        SceneObjectPtr<TransformComponent> GetRoot() const { return m_root; }
        const List_sp<SceneObjectPtr<TransformComponent>>& GetBones() const { return m_bones; }

        ObjectPtr<Material> GetMaterial(int index) const;
        void            SetMaterial(int index, ObjectPtr<Material> material);
        size_t          AddMaterial(ObjectPtr<Material> material = nullptr);
        size_t          GetMaterialCount() const { return m_materialsSize; }

        // 每帧由 Animator 调用，更新骨骼矩阵到 GPU
        void UpdateBoneMatrices(const array_list<Matrix4f>& boneMatrices);

        // 从当前场景骨骼 Transform 计算并上传骨骼矩阵（Play + 编辑器通用）
        void UpdateSkinningMatrices();

        bool HasBounds() const override { return false; }
        void GetSubscribeObserverHandles(array_list<ObjectHandle>& out) override;

    protected:
        void OnNotifyObserver(ObjectHandle inDependency, DependencyObjectState msg) override;
        void ResizeMaterials(size_t size);
        void OnTransformChanged() override;
        void OnMeshChanged();
        void OnMaterialChanged();
        void RebuildBoneReferences();
        void CollectObjectReferences(array_list<ObjectHandle>& references) const override;
    protected:
        CORELIB_REFL_DECL_FIELD(m_materials, new ListItemAttribute(cltypeof<Material>()));
        List_sp<ObjectPtr<Material>> m_materials;

        CORELIB_REFL_DECL_FIELD(m_priorities);
        List_sp<int32_t> m_priorities;

        size_t m_materialsSize = 0;

        CORELIB_REFL_DECL_FIELD(m_skinnedMesh);
        ObjectPtr<SkinnedMesh> m_skinnedMesh;

        CORELIB_REFL_DECL_FIELD(m_root);
        SceneObjectPtr<TransformComponent> m_root;

        CORELIB_REFL_DECL_FIELD(m_bones, new HidePropertyAttribute, new NoSerializableAttribtue());
        List_sp<SceneObjectPtr<TransformComponent>> m_bones = mksptr(new List<SceneObjectPtr<TransformComponent>>);

        CORELIB_REFL_DECL_FIELD(m_isCastShadow);
        bool m_isCastShadow = true;

        SPtr<SkinnedMeshRenderObject>    m_renderObject;
    };

}
