#include "Assets/NodeCollection.h"
#include <Pulsar/Node.h>
#include <Pulsar/Components/TransformComponent.h>
#include <Pulsar/World.h>
#include <Pulsar/AssetManager.h>

#include <ranges>
#include <utility>
#include <sstream>
#include <CoreLib.Serialization/JsonSerializer.h>

namespace pulsar
{
    void NodeCollection::Serialize(SerializeContext& context)
    {
        auto node = context.Node;
        context.EmbeddedField("Nodes", m_nodes);
        if (node.IsReading()) RemoveMissingSceneObjects(m_nodes);
        SerializeSceneObjectList(node, "RootNodes", m_rootNodes);
        size_t count = node.IsWriting() ? m_templateInstances.size() : 0;
        auto instances = node.Field("TemplateInstances");
        if (instances.PrepareArray(count))
        {
            if (node.IsReading()) m_templateInstances.resize(count);
            for (size_t index = 0; index < count; ++index)
            {
                auto item = instances.Element(index);
                if (!item.PrepareObject()) continue;
                auto& instance = m_templateInstances[index];
                ser::Field(item, "Template", instance.Template);
                auto rootsArchive = item.Field("Roots");
                size_t rootCount = node.IsWriting() ? instance.RootNodes.size() : 0;
                if (rootsArchive.PrepareArray(rootCount))
                {
                    if (node.IsReading()) instance.RootNodes.resize(rootCount);
                    for (size_t rootIndex = 0; rootIndex < rootCount; ++rootIndex)
                        ReadWriteValue(rootsArchive.Element(rootIndex), instance.RootNodes[rootIndex]);
                }
            }
        }
    }

    void NodeCollection::OnDestroy()
    {
        base::OnDestroy();
        const auto count = m_rootNodes->size();
        for (int i = count - 1; i >= 0; --i)
        {
            auto node = m_rootNodes->at(i);
            if (node)
            {
                RemoveNode(node);
            }
        }
        auto remainingNodes = *m_nodes;
        for (const auto& node : remainingNodes)
            if (node) RemoveNode(node.Weak());
    }

    ObjectPtr<Node> NodeCollection::FindNodeByName(index_string name) const
    {
        for (const auto& node : *m_rootNodes)
        {
            if (node->GetIndexName() == name)
            {
                return node;
            }
        }
        return {};
    }

    ObjectPtr<Node> NodeCollection::FindNodeByPath(string_view name) const
    {
        assert(false);
        return ObjectPtr<Node>();
    }

    ObjectPtr<Node> NodeCollection::NewNode(index_string name, const ObjectPtr<Node>& parent, ObjectFlags flags)
    {
        if (parent && parent->GetOwnerNodeCollection() != this) return {};
        if (parent && parent->HasObjectFlags(OF_Transient)) flags |= OF_Transient;
        auto node = NewObject<Node>(flags);
        if (!node) return {};
        node->SetIndexName(name);
        node->m_ownerCollection = this;
        if (!node->AddComponent<TransformComponent>())
        {
            DestroyObject(node);
            return {};
        }

        if (parent && !node->SetParent(parent))
        {
            DestroyObject(node);
            return {};
        }
        m_nodes->push_back(node);
        if (!parent) m_rootNodes->push_back(node.Weak());
        OnAddNode(node.Weak());
        return node.Weak();
    }

    void NodeCollection::RemoveNode(ObjectPtr<Node> node)
    {
        if (!node || (node->GetOwnerNodeCollection() && node->GetOwnerNodeCollection() != this)) return;
        if (auto transform = node->GetTransform())
        {
            auto children = *transform->GetChildren();
            for (const auto& child : children | std::views::reverse)
                if (child) RemoveNode(child->GetNode());
        }

        OnRemoveNode(node);

        auto owner = node.Lock();
        std::erase(*m_nodes, node);
        for (size_t i = 0; i < m_rootNodes->size(); ++i)
        {
            if (m_rootNodes->at(i).GetHandle() == node.GetHandle())
            {
                m_rootNodes->RemoveAt((int)i);
                break;
            }
        }

        DestroyObject(node);
    }

    void NodeCollection::RegisterRootNode(const ObjectPtr<Node>& node)
    {
        m_rootNodes->push_back(node);
    }

    void NodeCollection::UnregisterRootNode(const ObjectPtr<Node>& node)
    {
        std::erase(*m_rootNodes, node);
    }


    NodeCollection::NodeCollection()
    {
        init_sptr_member(m_rootNodes);
        init_sptr_member(m_nodes);
    }

    void NodeCollection::AddTemplateInstance(ObjectPtr<NodeCollection> tmpl)
    {
        TemplateInstanceInfo info;
        info.Template = tmpl.Lock();
        info.RootNodes = CombineFrom(tmpl);
        m_templateInstances.push_back(std::move(info));
    }

    void NodeCollection::RemoveTemplateInstance(int index)
    {
        assert(index >= 0 && index < (int)m_templateInstances.size());
        auto& info = m_templateInstances[index];
        for (auto& root : info.RootNodes)
        {
            if (root)
                RemoveNode(root);
        }
        m_templateInstances.erase(m_templateInstances.begin() + index);
    }

    int NodeCollection::FindTemplateInstanceIndex(ObjectPtr<Node> node) const
    {
        if (!node->IsTemplateInstance())
            return -1;

        // 向上找到最顶层的 template 节点（parent 不再是 template 节点时即为根）
        ObjectPtr<Node> root = node;
        while (true)
        {
            auto parentTransform = root->GetTransform()->GetParent();
            if (!parentTransform)
                break;
            auto parentNode = parentTransform->GetNode();
            if (!parentNode->IsTemplateInstance())
                break;
            root = parentNode;
        }

        // 在 m_templateInstances 里找哪个实例的 RootNodes 包含这个根节点
        for (int i = 0; i < (int)m_templateInstances.size(); ++i)
        {
            for (auto& r : m_templateInstances[i].RootNodes)
            {
                if (r.GetHandle() == root.GetHandle())
                    return i;
            }
        }
        return -1;
    }

    void NodeCollection::RemoveTemplateInstanceByNode(ObjectPtr<Node> node)
    {
        int index = FindTemplateInstanceIndex(node);
        if (index >= 0)
            RemoveTemplateInstance(index);
    }

    static void _ClearTemplateInstanceRecursive(ObjectPtr<Node> node)
    {
        if (!node)
            return;
        node->ClearTemplateLocalId();
        for (auto& comp : node->GetAllComponentArray())
        {
            if (comp)
                comp->ClearTemplateLocalId();
        }
        for (auto& child : *node->GetTransform()->GetChildren())
        {
            _ClearTemplateInstanceRecursive(child->GetNode());
        }
    }

    void NodeCollection::UnpackTemplateInstance(int index)
    {
        assert(index >= 0 && index < (int)m_templateInstances.size());
        auto& info = m_templateInstances[index];
        for (auto& root : info.RootNodes)
        {
            if (root)
                _ClearTemplateInstanceRecursive(root);
        }
        m_templateInstances.erase(m_templateInstances.begin() + index);
    }

    void NodeCollection::UnpackTemplateInstanceByNode(ObjectPtr<Node> node)
    {
        int index = FindTemplateInstanceIndex(node);
        if (index >= 0)
            UnpackTemplateInstance(index);
    }

    array_list<ObjectPtr<Node>> NodeCollection::CombineFrom(ObjectPtr<NodeCollection> collection)
    {
        if (!collection) return {};
        auto sourceNodes = *collection->m_nodes;
        auto sourceRoots = *collection->GetRootNodes();
        ObjectTable remap;
        remap.emplace(collection.GetHandle(), RCPtr<NodeCollection>::FromHandle(GetObjectHandle()));
        if (!CopyObjectGraph(collection, remap)) return {};
        array_list<ObjectPtr<Node>> nodes;
        array_list<ObjectPtr<Node>> roots;
        auto* sourceAsset = PersistentManager::Find(collection->GetAssetGuid());
        for (const auto& source : sourceNodes)
        {
            if (!source) continue;
            auto found = remap.find(source.GetHandle());
            if (found == remap.end()) continue;
            auto node = cast<Node>(found->second);
            node->m_ownerCollection = this;
            if (sourceAsset) node->m_templateLocalId = sourceAsset->GetLocalId(source.GetHandle());
            m_nodes->push_back(node);
            nodes.push_back(node.Weak());
        }
        for (const auto& source : sourceRoots)
        {
            if (!source) continue;
            auto found = remap.find(source.GetHandle());
            if (found == remap.end()) continue;
            auto node = cast<Node>(found->second);
            RegisterRootNode(node.Weak());
            roots.push_back(node.Weak());
        }
        for (const auto& node : nodes) OnAddNode(node);
        return roots;
    }

    RCPtr<NodeCollection> NodeCollection::InstantiateRuntime() const
    {
        return cast<NodeCollection>(InstantiateAsset(ObjectPtrBase(GetObjectHandle())));
    }

    void NodeCollection::CollectObjectReferences(array_list<ObjectHandle>& references) const
    {
        base::CollectObjectReferences(references);
        for (auto& inst : m_templateInstances)
        {
            if (inst.Template)
                references.push_back(inst.Template.GetHandle());
        }
    }

    void NodeCollection::BeginScene(World* world)
    {
        m_runtimeWorld = world;
        for (auto& node : *m_nodes)
        {
            node->BeginNode(this);
        }
        for (auto& node : *m_rootNodes)
        {
            node->GetTransform()->MakeTransformChanged();
        }
    }

    void NodeCollection::EndScene()
    {
        // 拷贝后再遍历，防止 EndComponent 回调链中修改 m_nodes 导致迭代器失效
        auto nodesCopy = *m_nodes;
        for (auto& node : nodesCopy)
        {
            if (node) node->EndNode();
        }
        m_runtimeWorld = nullptr;
    }

    void NodeCollection::Tick(Ticker ticker)
    {
        auto nodes = *m_nodes;
        for (auto& node : nodes)
        {
            if (node && node->GetIsActive())
            {
                node->OnTick(ticker);
            }
        }
    }

    void NodeCollection::BeginPlay()
    {
        auto nodes = *m_nodes;
        for (auto& node : nodes)
        {
            if (node && node->GetIsActive())
            {
                node->BeginPlay();
            }
        }
    }

    void NodeCollection::EndPlay()
    {
        auto nodes = *m_nodes;
        for (auto& node : nodes)
        {
            if (node) node->EndPlay();
        }
    }

    void NodeCollection::OnAddNode(ObjectPtr<Node> node)
    {
        if (m_runtimeWorld)
        {
            if (!node->m_isBegun)  // 检查是否已经 Begin，而非是否有归属
            {
                node->BeginNode(this);
            }
            if (m_runtimeWorld->GetPlaying() && node->GetIsActive())
            {
                node->BeginPlay();
            }
        }
    }

    void NodeCollection::OnRemoveNode(ObjectPtr<Node> node)
    {
        if (m_runtimeWorld)
        {
            node->EndNode();
        }
    }

} // namespace pulsar
