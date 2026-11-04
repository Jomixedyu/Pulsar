#include "Assets/NodeCollection.h"
#include <Pulsar/Node.h>
#include <Pulsar/World.h>
#include <Pulsar/AssetManager.h>

#include <utility>
#include <sstream>
#include <CoreLib.Serialization/JsonSerializer.h>

namespace pulsar
{
    void NodeCollection::Serialize(ser::Archive& s)
    {
        base::Serialize(s);
        if (s.IsWriting())
        {
            size_t nodeCount = 0;
            for (auto& node : *m_nodes)
            {
                if (!node || node->IsTransientObject() || node->IsTemplateInstance())
                    continue;
                ++nodeCount;
            }
            auto nodes = s.Field("Nodes");
            if (nodes.Array(nodeCount))
            {
                size_t i = 0;
                for (auto& node : *m_nodes)
                {
                    if (!node || node->IsTransientObject() || node->IsTemplateInstance())
                        continue;
                    auto item = nodes.Element(i++);
                    if (item.Object())
                    {
                        std::string idStr = node->GetSceneObjectGuid().to_string();
                        ser::ArchiveField(item, "Id", idStr);
                        node->BeginSerialize(item);
                    }
                }
            }
            size_t rootCount = 0;
            for (auto node : *m_rootNodes)
            {
                if (!node || node->IsTransientObject() || node->IsTemplateInstance())
                    continue;
                ++rootCount;
            }
            auto rootNodes = s.Field("RootNodes");
            if (rootNodes.Array(rootCount))
            {
                size_t i = 0;
                for (auto node : *m_rootNodes)
                {
                    if (!node || node->IsTransientObject() || node->IsTemplateInstance())
                        continue;
                    std::string guidStr = node->GetSceneObjectGuid().to_string();
                    ser::ReadWriteArchiveValue(rootNodes.Element(i++), guidStr);
                }
            }
            // prefab instances: only the template asset guid is stored; the instance
            // nodes are re-instantiated on load
            size_t tmplCount = 0;
            for (auto& inst : m_templateInstances)
            {
                if (inst.Template)
                    ++tmplCount;
            }
            auto templateInstances = s.Field("TemplateInstances");
            if (templateInstances.Array(tmplCount))
            {
                size_t i = 0;
                for (auto& inst : m_templateInstances)
                {
                    if (!inst.Template)
                        continue;
                    std::string guidStr = inst.Template.GetGuid().to_string();
                    ser::ReadWriteArchiveValue(templateInstances.Element(i++), guidStr);
                }
            }
        }
        else
        {
            // pass 1: construct node stubs and register them in the object table
            array_list<ObjectPtr<Node>> stubNodes;
            size_t nodeCount = 0;
            auto nodes = s.Field("Nodes");
            if (nodes.Array(nodeCount))
            {
                for (size_t i = 0; i < nodeCount; ++i)
                {
                    auto item = nodes.Element(i);
                    std::string idStr;
                    if (item.Object() && ser::ArchiveField(item, "Id", idStr))
                    {
                        auto nodeId = guid_t::parse(idStr);
                        auto newNode = ConstructNode("Node", nodeId);
                        RegisterSceneObject(nodeId, newNode);
                        stubNodes.push_back(newNode);
                    }
                    else
                    {
                        // Keep array indices stable for the remaining passes.
                        stubNodes.push_back(ObjectPtr<Node>{});
                    }
                }
            }
            // pass 2: node fields + component stubs (component references resolve
            // only after every node/component exists, hence the split)
            size_t nodeCount2 = 0;
            auto nodes2 = s.Field("Nodes");
            if (nodes2.Array(nodeCount2))
            {
                for (size_t i = 0; i < nodeCount2; ++i)
                {
                    auto item = nodes2.Element(i);
                    if (item.Object() && stubNodes[i])
                    {
                        stubNodes[i]->BeginSerialize(item);
                    }
                }
            }
            // pass 3: component data
            size_t nodeCount3 = 0;
            auto nodes3 = s.Field("Nodes");
            if (nodes3.Array(nodeCount3))
            {
                for (size_t i = 0; i < nodeCount3; ++i)
                {
                    auto item = nodes3.Element(i);
                    if (item.Object() && stubNodes[i])
                    {
                        stubNodes[i]->EndSerialize(item);
                    }
                }
            }
            // root nodes
            size_t rootCount = 0;
            auto rootNodes = s.Field("RootNodes");
            if (rootNodes.Array(rootCount))
            {
                for (size_t i = 0; i < rootCount; ++i)
                {
                    std::string guidStr;
                    ser::ReadWriteArchiveValue(rootNodes.Element(i), guidStr);
                    if (auto foundNode = cast<Node>(FindSceneObject(guid_t::parse(guidStr))))
                        RegisterRootNode(foundNode);
                }
            }
            // prefab instances: expand right away (iterative, safe)
            size_t tmplCount = 0;
            auto templateInstances = s.Field("TemplateInstances");
            if (templateInstances.Array(tmplCount))
            {
                for (size_t i = 0; i < tmplCount; ++i)
                {
                    std::string guidStr;
                    ser::ReadWriteArchiveValue(templateInstances.Element(i), guidStr);
                    auto tmpl = AssetManager::Get()->LoadAssetById<NodeCollection>(guid_t::parse(guidStr));
                    if (tmpl)
                    {
                        TemplateInstanceInfo info;
                        info.Template = tmpl;
                        info.RootNodes = CombineFrom(tmpl);
                        m_templateInstances.push_back(std::move(info));
                    }
                }
            }
            m_serializationSourceCollectionGuid = {};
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
        auto node = BeginNewNode(name, parent, flags);
        EndNewNode(node);
        return node;
    }

    void NodeCollection::RemoveNode(ObjectPtr<Node> node)
    {
        const auto transform = node->GetTransform();
        const auto count = (int)transform->GetChildCount();
        for (int i = count - 1; i >= 0; --i)
        {
            const auto child = transform->GetChildren()->at(i)->GetNode();
            RemoveNode(child);
            transform->GetChildren()->RemoveAt(i);
        }

        OnRemoveNode(node);

        std::erase(*m_nodes, node);
        for (size_t i = 0; i < m_rootNodes->size(); ++i)
        {
            if (m_rootNodes->at(i).GetHandle() == node.GetHandle())
            {
                m_rootNodes->RemoveAt((int)i);
                break;
            }
        }

        DestroyObject(node, true);
        std::erase(*m_collectionHandles, node.GetHandle());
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
        init_sptr_member(m_collectionHandles);
    }

    ObjectPtr<Node> NodeCollection::BeginNewNode(index_string name, const ObjectPtr<Node>& parent, ObjectFlags flags)
    {
        auto node = ConstructNode(name, {}, flags);
        if (parent)
        {
            node->SetParent(parent);
        }
        else
        {
            m_rootNodes->push_back(node);
        }
        m_collectionHandles->push_back(node.GetHandle());
        return node;
    }

    void NodeCollection::EndNewNode(ObjectPtr<Node> node)
    {
        OnAddNode(node);
    }

    ObjectPtr<Node> NodeCollection::ConstructNode(index_string name, guid_t guid, ObjectFlags flags)
    {
        auto newNode = mksptr(new Node);
        newNode->SetIndexName(name);
        newNode->SetObjectFlags(newNode->GetObjectFlags() | flags | OF_LifecycleManaged);
        newNode->SceneObjectConstruct(guid);

        auto node = cast<Node>(ObjectPtrBase{newNode->GetObjectHandle()});
        node->m_ownerCollection = this;   // 设置静态归属，IStringify_Stringify 能正确找到资产 GUID
        m_nodes->push_back(node);
        return node;
    }

    ObjectPtr<SceneObject> NodeCollection::FindSceneObject(guid_t sceneObjId) const
    {
        auto it = m_guidToNode.find(sceneObjId);
        if (it != m_guidToNode.end())
        {
            return it->second;
        }
        return {};
    }

    void NodeCollection::RegisterSceneObject(const guid_t& guid, const ObjectPtr<SceneObject>& obj)
    {
        m_guidToNode.insert({guid, obj});
    }

    void NodeCollection::ResolveSceneObjectReferences(Object& object) const
    {
        const auto& sourceGuid = m_serializationSourceCollectionGuid.is_empty()
            ? GetAssetGuid() : m_serializationSourceCollectionGuid;
        pulsar::ResolveSceneObjectReferences(object, m_guidToNode, sourceGuid);
    }



    void NodeCollection::AddTemplateInstance(RCPtr<NodeCollection> tmpl)
    {
        TemplateInstanceInfo info;
        info.Template = tmpl;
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
        node->ClearSourceGuidInTemplate();
        for (auto& comp : node->GetAllComponentArray())
        {
            if (comp)
                comp->ClearSourceGuidInTemplate();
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

    array_list<ObjectPtr<Node>> NodeCollection::CombineFrom(RCPtr<NodeCollection> collection)
    {
        // 临时 finder：oldGuid → 新建对象（节点和组件）
        // 重定向表：模板对象 GUID → 新实例对象（节点和组件）
        SceneObjectTable tempFinder;

        // Step 1: 预构建所有新节点和组件，建立 oldGuid → 新对象 的映射
        struct NodePair
        {
            ObjectPtr<Node> SrcNode;
            ObjectPtr<Node> NewNode;
        };
        array_list<NodePair> pairs;

        for (auto& srcNode : *collection->GetNodes())
        {
            // 创建新节点（新 GUID，自动加入 m_nodes）
            auto newNode = ConstructNode(srcNode->GetName());
            newNode->m_sourceGuidInTemplate = srcNode->GetSceneObjectGuid();

            // 映射：旧节点 GUID → 新节点
            tempFinder.emplace(srcNode->GetSceneObjectGuid(), newNode);

            pairs.push_back({ srcNode, newNode });
        }

        // Step 2: 复制节点字段 + 创建组件，注册进 tempFinder
        for (auto& [srcNode, newNode] : pairs)
            newNode->BeginInstantiate(srcNode, &tempFinder);

        // Step 3: 反序列化 component 数据（需要完整映射表）
        for (auto& [srcNode, newNode] : pairs)
            newNode->EndInstantiate(srcNode, &tempFinder);

        // Step 3.5: 反序列化完成后，标记所有 transform matrix 为 dirty
        // 因为 m_isDirtyMatrix 默认为 false，反序列化不会改变它，
        // 导致 GetLocalToWorldMatrix() 返回未初始化的 identity 矩阵
        for (auto& [srcNode, newNode] : pairs)
        {
            if (auto t = newNode->GetTransform())
                t->MakeTransformChanged();
        }

        // Step 4: 注册所有新节点进 this 的 finder，确定 rootNodes
        for (auto& [srcNode, newNode] : pairs)
        {
            RegisterSceneObject(newNode->GetSceneObjectGuid(), newNode);

            // 同时注册该节点的组件
            for (auto& comp : newNode->GetAllComponentArray())
            {
                RegisterSceneObject(comp->GetSceneObjectGuid(), comp);
            }
        }

        // 没有 parent 的节点作为 root
        for (auto& [srcNode, newNode] : pairs)
        {
            if (newNode->GetTransform()->GetParent() == nullptr)
            {
                RegisterRootNode(newNode);
            }
        }

        // 收集本次展开的根节点
        array_list<ObjectPtr<Node>> newRoots;
        for (auto& [srcNode, newNode] : pairs)
        {
            if (newNode->GetTransform()->GetParent() == nullptr)
                newRoots.push_back(newNode);
        }

        // Step 5: 如果场景正在运行，启动所有新节点（BeginNode → BeginComponent → 渲染注册）
        // 所有节点都处理完后再统一 Begin，确保组件初始化时引用已全部就绪
        for (auto& [srcNode, newNode] : pairs)
        {
            OnAddNode(newNode);
        }

        return newRoots;
    }

    void NodeCollection::OnCollectAssetDependencies(array_list<guid_t>& deps)
    {
        for (auto& node : *m_nodes)
        {
            if (node->IsTransientObject())
            {
                continue;
            }
            if (node->IsTemplateInstance())
            {
                continue;
            }
            node->GetDependenciesAsset(deps);
        }
        // 模板资产依赖
        for (auto& inst : m_templateInstances)
        {
            if (inst.Template)
                deps.push_back(inst.Template.GetGuid());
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
            node->EndNode();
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
            if (node && node->GetIsActive())
            {
                node->EndPlay();
            }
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
