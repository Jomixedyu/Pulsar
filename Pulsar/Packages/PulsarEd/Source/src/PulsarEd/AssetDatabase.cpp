#include "AssetDatabase.h"

#include "AssetProviders/AssetProvider.h"
#include "AssetFileTransaction.h"
#include "Workspace.h"
#include <Pulsar/Assets/NodeCollection.h>
#include <CoreLib.Serialization/JsonFormat.h>
#include <CoreLib/File.h>
#include <PulsarEd/AssetProviders/AssetProvider.h>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <gfx/GFXImage.h>
#include <ranges>
#include <unordered_set>
#include <utility>

namespace pulsared
{

    static std::recursive_mutex& _AssetFileMutex()
    {
        static std::recursive_mutex mutex;
        return mutex;
    }

    static auto& _DirtyObjects()
    {
        static std::unordered_set<RCPtr<ObjectBase>> set;
        return set;
    }


    class PackageAssetRegistry
    {
    public:
        hash_map<guid_t, string> AssetPathMapping;
    };

    static hash_map<string, PackageAssetRegistry> _AssetRegistry;

    SPtr<AssetMetaData> ReadAssetMeta(const std::filesystem::path& path)
    {
        auto data = ser::json::Parse(FileUtil::ReadAllText(path));
        return data ? AssetMetaData::Read(ser::NodeAccessor::CreateReader(*data)) : nullptr;
    }

    static void _Scan(std::shared_ptr<AssetFileNode> node, const std::function<void(std::shared_ptr<AssetFileNode>)>& proc)
    {
        for (auto& i : std::filesystem::directory_iterator(node->PhysicsPath))
        {
            std::shared_ptr<AssetFileNode> newNode = mksptr(new AssetFileNode);

            newNode->IsFolder = i.is_directory();
            newNode->PhysicsPath = i.path();
            auto name = newNode->IsFolder ? i.path().filename() : i.path().stem();
            newNode->AssetName = StringUtil::StringCast(name.u8string());
            newNode->AssetPath = node->AssetPath + '/' + newNode->AssetName;

            if (newNode->GetPhysicsNameExt() == ".pmeta")
            {
                newNode->AssetMeta = ReadAssetMeta(newNode->PhysicsPath);
                if (!newNode->AssetMeta || !newNode->AssetMeta->Guid)
                {
                    Logger::Log("Invalid asset metadata: " + newNode->PhysicsPath.string(), LogLevel::Error);
                    continue;
                }

                if (!AssemblyManager::GlobalFindType(newNode->AssetMeta->GetRootType()))
                {
                    // orphan asset: its type no longer exists in the engine; keep it out of the tree
                    Logger::Log("asset skipped, unknown type [" + newNode->AssetMeta->GetRootType() + "]: " + newNode->PhysicsPath.string(), LogLevel::Warning);
                    continue;
                }
            }
            else if (!newNode->IsFolder)
            {
                continue;
            }

            proc(newNode);

            if (newNode->IsFolder)
            {
                _Scan(newNode, proc);
            }
            node->AddChild(newNode);
        }
        node->Sort();
    }

    static void _OnWorkspaceOpened()
    {
        if (AssetDatabase::ThumbnailCacheInst)
        {
            AssetDatabase::ThumbnailCacheInst->ClearCache();
        }
    }

    static std::array<std::filesystem::path, 3> AssetFiles(const std::filesystem::path& meta_path)
    {
        auto data_path = meta_path;
        auto bulk_path = meta_path;
        data_path.replace_extension(".passet");
        bulk_path.replace_extension(".pbulk");
        return {meta_path, data_path, bulk_path};
    }

    static void TrackBulkChanges(Asset& asset)
    {
        asset.GetBulkDataManager().OnModified = [root = asset.GetRootObject()]()
        {
            if (root) AssetDatabase::MarkDirty(root);
        };
    }

    RCPtr<ObjectBase> AssetDatabase::LoadAssetAtPath(string_view path)
    {
        std::lock_guard lock(_AssetFileMutex());
        auto root = FileTree->Find(path);
        if (!root || !root->AssetMeta)
        {
            Logger::Log("Asset not found: " + string(path), LogLevel::Error);
            return {};
        }
        if (auto* loaded = PersistentManager::Find(root->AssetMeta->Guid))
            return loaded->GetRootObject().Lock();

        struct PendingAsset
        {
            AssetFileNodePtr File;
            SPtr<AssetMetaData> Meta;
            Asset* Instance = nullptr;
        };
        std::vector<PendingAsset> pending;
        array_list<RCPtr<ObjectBase>> created;
        pending.push_back({root});
        std::unordered_set<guid_t> visited{root->AssetMeta->Guid};
        auto fail = [&](const string& reason) -> RCPtr<ObjectBase>
        {
            for (const auto& object : created)
                if (object) DestroyObject(object);
            Logger::Log("Failed to load asset " + string(path) + ": " + reason, LogLevel::Error);
            return {};
        };

        try
        {
            for (size_t index = 0; index < pending.size(); ++index)
            {
                auto file = pending[index].File;
                auto meta = ReadAssetMeta(file->PhysicsPath);
                if (!meta || meta->Guid != file->AssetMeta->Guid || !AssemblyManager::GlobalFindType(meta->GetRootType()))
                    return fail("Invalid metadata: " + file->AssetPath);
                pending[index].Meta = meta;
                for (const auto& dependency : meta->Dependencies)
                {
                    if (!visited.insert(dependency).second || PersistentManager::IsLoaded(dependency)) continue;
                    auto dependencyPath = GetPathByGuid(dependency);
                    if (dependencyPath.empty()) continue;
                    auto node = FileTree->Find(dependencyPath);
                    if (!node || !node->AssetMeta || node->AssetMeta->Guid != dependency)
                        return fail("Invalid dependency: " + dependencyPath);
                    pending.push_back({node});
                }
            }

            for (auto& entry : pending)
            {
                auto asset = std::make_unique<Asset>(entry.Meta->Guid);
                if (!asset->CreateObjects(*entry.Meta, created))
                    return fail("Invalid object table: " + entry.File->AssetPath);
                entry.Instance = PersistentManager::Register(std::move(asset));
                if (!entry.Instance) return fail("Failed to register asset: " + entry.File->AssetPath);
                TrackBulkChanges(*entry.Instance);
            }

            for (auto& entry : pending)
            {
                auto [meta_path, assetPath, bulkPath] = AssetFiles(entry.File->PhysicsPath);
                if (!entry.Instance->GetBulkDataManager().Open(bulkPath))
                    return fail("Invalid bulk index: " + bulkPath.string());
                auto data = ser::json::Parse(FileUtil::ReadAllText(assetPath));
                if (!data || !entry.Instance->DeserializeObjects(*data))
                    return fail("Invalid object data: " + entry.File->AssetPath);
            }

            for (const auto& object : created)
                if (object) object->PostLoad();
            for (auto& entry : pending) entry.File->AssetMeta = std::move(entry.Meta);
            return pending.front().Instance->GetRootObject().Lock();
        }
        catch (const std::exception& error)
        {
            return fail(error.what());
        }
    }

    RCPtr<ObjectBase> AssetDatabase::LoadAssetById(guid_t id)
    {
        for (auto& [packageName, registry] : _AssetRegistry)
        {
            auto it = registry.AssetPathMapping.find(id);
            if (it != registry.AssetPathMapping.end())
            {
                return LoadAssetAtPath(it->second);
            }
        }
        return nullptr;
    }
    bool AssetDatabase::ExistsAssetPath(string_view path)
    {
        string pathStr{path};

        auto node = FileTree->Find(path).get();
        return node != nullptr;
    }

    string AssetDatabase::GetPathByGuid(guid_t id)
    {
        for (auto& [package, registry] : _AssetRegistry)
        {
            auto it = registry.AssetPathMapping.find(id);
            if (it != registry.AssetPathMapping.end())
            {
                return it->second;
            }
        }

        return {};
    }
    string AssetDatabase::GetPathByAsset(const ObjectPtrBase& asset)
    {
        return asset ? GetPathByGuid(asset->GetAssetGuid()) : string{};
    }

    guid_t AssetDatabase::GetGuidByPath(string_view path)
    {
        for (auto& [package, registry] : _AssetRegistry)
        {
            for (auto& [k, v] : registry.AssetPathMapping)
            {
                if (v == path)
                    return k;
            }
        }
        return {};
    }
    string AssetDatabase::GetUniquePath(string_view path)
    {
        string p {path};
        while (ExistsAssetPath(p))
        {
            p += "1";
        }
        return p;
    }


    static array_list<ObjectPtr<ObjectBase>> FindAssetRoots(const ObjectPtr<ObjectBase>& object)
    {
        if (!object || object->HasObjectFlags(OF_Transient)) return {};
        if (object->IsPersistent()) return {object};
        if (auto member = cast<SceneObject>(object))
        {
            auto* scene = member->GetOwnerNodeCollection();
            if (scene && scene->IsPersistent()) return {ObjectPtr<ObjectBase>::FromHandle(scene->GetObjectHandle())};
        }
        return PersistentManager::GetContainingAssets(object.GetHandle());
    }

    void AssetDatabase::ResolveDirty(const ObjectPtr<ObjectBase>& object) noexcept
    {
        for (const auto& root : FindAssetRoots(object)) _DirtyObjects().erase(root.Lock());
    }

    bool AssetDatabase::ExistsAsset(const ObjectPtr<ObjectBase>& asset)
    {
        return !GetPathByAsset(asset).empty();
    }

    static bool WriteAssetFiles(Asset& record, const string& assetPath, const std::filesystem::path& metaPath, AssetMetaData& metadata)
    {
        auto [meta_path, assetPhysicalPath, bulkPhysicalPath] = AssetFiles(metaPath);
        auto tempBulkPath = bulkPhysicalPath;
        tempBulkPath += ".tmp";
        auto& bulkManager = record.GetBulkDataManager();
        auto tempJsonPath = assetPhysicalPath;
        tempJsonPath += ".tmp";
        auto tempMetaPath = meta_path;
        tempMetaPath += ".tmp";
        std::error_code ec;
        for (const auto& temporary : { tempJsonPath, tempMetaPath, tempBulkPath })
        {
            std::filesystem::remove(temporary, ec);
            if (ec)
            {
                Logger::Log("Failed to remove stale temporary file " + temporary.string() + ": " + ec.message(), LogLevel::Error);
                return false;
            }
        }
        auto cleanup = [&]()
        {
            for (const auto& temporary : { tempJsonPath, tempMetaPath, tempBulkPath })
            {
                std::error_code cleanupError;
                std::filesystem::remove(temporary, cleanupError);
                if (cleanupError)
                    Logger::Log("Failed to clean temporary file " + temporary.string() + ": " + cleanupError.message(), LogLevel::Warning);
            }
        };

        AssetSaveData output;
        try
        {
            if (!record.Serialize(output))
            {
                bulkManager.ClearPendingSave();
                Logger::Log("Failed to serialize asset: " + assetPath, LogLevel::Error);
                return false;
            }
            output.Meta.Tags = metadata.Tags;
            ser::Value meta;
            output.Meta.Write(ser::NodeAccessor::CreateWriter(meta));
            if (!FileUtil::WriteAllText(tempJsonPath, ser::json::Stringify(output.Data, true)) ||
                !FileUtil::WriteAllText(tempMetaPath, ser::json::Stringify(meta, true)) ||
                !bulkManager.Stage(tempBulkPath))
            {
                cleanup();
                bulkManager.ClearPendingSave();
                Logger::Log("Failed to stage asset files: " + assetPath, LogLevel::Error);
                return false;
            }
        }
        catch (const std::exception& error)
        {
            cleanup();
            bulkManager.ClearPendingSave();
            Logger::Log("Failed to serialize asset " + assetPath + ": " + error.what(), LogLevel::Error);
            return false;
        }

        const bool creating = !metadata.Guid;
        if (creating && !PersistentManager::CanRegister(record))
        {
            cleanup();
            bulkManager.ClearPendingSave();
            return false;
        }
        std::vector<AssetFileUpdate> updates;
        updates.push_back({ assetPhysicalPath, tempJsonPath, creating });
        updates.push_back({ meta_path, tempMetaPath, creating });
        updates.push_back({ bulkPhysicalPath, tempBulkPath, creating });
        auto transaction = CommitAssetFiles(updates, guid_t::create_new().to_string());
        cleanup();
        if (!transaction.Succeeded)
        {
            bulkManager.ClearPendingSave();
            Logger::Log("Failed to save asset " + assetPath + ": " + transaction.Message, LogLevel::Error);
            return false;
        }
        if (!transaction.Message.empty()) Logger::Log(transaction.Message, LogLevel::Warning);

        bulkManager.Commit(bulkPhysicalPath);
        record.CommitSave(std::move(output.Objects));
        metadata = std::move(output.Meta);
        return true;
    }

    bool AssetDatabase::Save(const ObjectPtr<ObjectBase>& object)
    {
        if (!object) return false;
        if (!object->IsPersistent())
        {
            auto roots = FindAssetRoots(object);
            bool success = !roots.empty();
            for (const auto& root : roots)
                if (!Save(root)) success = false;
            return success;
        }
        const auto asset = object.Lock();
        if (!asset) return false;
        if (!IsDirty(object)) return true;
        if (!OnRequestSaveAsset.IsValidReturnInvoke(object)) return false;

        {
            std::lock_guard lock(_AssetFileMutex());
            if (!asset) return false;
            auto* record = PersistentManager::Find(asset->GetAssetGuid());
            if (!record) return false;
            auto assetPath = GetPathByAsset(asset);
            auto node = FileTree->Find(assetPath);
            if (!node || !node->AssetMeta)
            {
                Logger::Log("Failed to find asset metadata for save: " + assetPath, LogLevel::Error);
                return false;
            }
            if (!WriteAssetFiles(*record, assetPath, node->PhysicsPath, *node->AssetMeta)) return false;
            ResolveDirty(asset);
        }

        OnSavedAsset.Invoke(asset.Weak());
        return true;
    }

    void AssetDatabase::SaveAll()
    {
        auto copy = _DirtyObjects();

        for (auto& item : copy)
        {
            Save(item);
        }

    }

    void AssetDatabase::CreateAsset(string_view folderPath, string_view assetName, Type* assetType)
    {
        auto attr = assetType->GetAttribute<CreateAssetAttribute>(false);
        RCPtr<ObjectBase> asset;
        if (attr && attr->GetInstantiatePath())
            asset = InstantiateAsset(LoadAssetAtPath(attr->GetInstantiatePath()));
        else
            asset = NewObject(assetType);
        if (!asset) return;
        asset->SetName(assetName);
        if (!CreateAsset(asset, GetUniquePath(string{folderPath} + "/" + string{assetName}))) DestroyObject(asset);
    }

    bool AssetDatabase::CreateAsset(const ObjectPtr<ObjectBase>& asset, string_view path)
    {
        std::lock_guard lock(_AssetFileMutex());
        if (path.empty() || path.ends_with('/') || ExistsAssetPath(path)) return false;
        const auto guid = guid_t::create_new();
        auto record = std::make_unique<Asset>(guid, asset);
        if (!PersistentManager::CanRegister(*record)) return false;
        const string assetPath{path};
        const auto package = GetPackageName(assetPath);
        auto folder = FileTree->GetChild(package);
        if (!folder || !folder->IsFolder || package.size() == assetPath.size()) return false;
        auto metaPath = folder->PhysicsPath;
        for (auto segment : string_view(assetPath).substr(package.size() + 1) | std::views::split('/'))
        {
            const string_view name{segment};
            if (name.empty() || name == "." || name == ".." || name.find_first_of("\\:") != string_view::npos) return false;
            if (folder) folder = folder->GetChild(name);
            if (folder && !folder->IsFolder) return false;
            metaPath /= jxcorlib::StrToU8Path(name);
        }
        metaPath += ".pmeta";
        std::error_code error;
        for (const auto& file : AssetFiles(metaPath))
            if (std::filesystem::exists(file, error) || error) return false;
        if (!OnRequestCreateAsset.IsValidReturnInvoke(asset, assetPath) || !OnRequestSaveAsset.IsValidReturnInvoke(asset)) return false;
        if (!PersistentManager::CanRegister(*record)) return false;

        auto containers = PersistentManager::GetContainingAssets(asset.GetHandle());
        auto metadata = std::make_shared<AssetMetaData>();
        TrackBulkChanges(*record);
        if (!WriteAssetFiles(*record, assetPath, metaPath, *metadata)) return false;
        if (!PersistentManager::Register(std::move(record))) return false;
        auto node = FileTree->PrepareChildFile(assetPath, ".pmeta");
        node->AssetMeta = std::move(metadata);
        _AssetRegistry[package].AssetPathMapping[guid] = assetPath;
        for (const auto& container : containers) MarkDirty(container);
        OnCreatedAsset.Invoke(asset);
        OnSavedAsset.Invoke(asset);
        return true;
    }

    bool AssetDatabase::DeleteAssets(const array_list<string>& assetPaths, array_list<string>* errinfo)
    {
        std::lock_guard lock(_AssetFileMutex());
        array_list<AssetFileNodePtr> nodes;
        std::vector<AssetFileUpdate> updates;
        std::unordered_set<guid_t> seen;
        for (const auto& path : assetPaths)
        {
            auto node = FileTree->Find(path);
            if (!node || node->IsFolder || !node->AssetMeta)
            {
                if (errinfo) errinfo->push_back("Invalid asset: " + path);
                return false;
            }
            if (!seen.insert(node->AssetMeta->Guid).second) continue;
            if (!OnRequestDeleteAsset.IsValidReturnInvoke(path, errinfo)) return false;
            nodes.push_back(node);
            for (const auto& file : AssetFiles(node->PhysicsPath)) updates.push_back({file, std::nullopt});
        }

        try
        {
            for (const auto& node : nodes)
                if (auto* asset = PersistentManager::Find(node->AssetMeta->Guid))
                    asset->GetBulkDataManager().LoadBeforeDetach();
        }
        catch (const std::exception& error)
        {
            if (errinfo) errinfo->push_back(error.what());
            Logger::Log(error.what(), LogLevel::Error);
            return false;
        }

        auto transaction = CommitAssetFiles(updates, guid_t::create_new().to_string());
        if (!transaction.Succeeded)
        {
            if (errinfo) errinfo->push_back(transaction.Message);
            Logger::Log(transaction.Message, LogLevel::Error);
            return false;
        }
        if (!transaction.Message.empty()) Logger::Log(transaction.Message, LogLevel::Warning);

        for (const auto& node : nodes)
        {
            const auto guid = node->AssetMeta->Guid;
            if (auto* asset = PersistentManager::Find(guid)) asset->GetBulkDataManager().DetachStorage();
            OnDeletedAsset.Invoke(node->AssetPath);
            node->Parent.lock()->RemoveChild(node);
            if (auto root = PersistentManager::GetLoadedAssetByGuid(guid))
            {
                ResolveDirty(root);
                DestroyObject(root);
            }
            _AssetRegistry.at(node->GetPackageName()).AssetPathMapping.erase(guid);
        }
        return true;
    }

    void AssetDatabase::DeleteEmptyFolder(string_view path)
    {
        auto node = FileTree->Find(path);
        if (node)
        {
            node->Parent.lock()->RemoveChild(node);
            if (std::filesystem::exists(node->PhysicsPath))
            {
                std::filesystem::remove(node->PhysicsPath);
            }
        }
    }

    void AssetDatabase::DeleteFolder(string_view path, array_list<string>* errinfo)
    {
        AssetFilter filter;
        filter.BlackList.push_back(cltypeof<FolderAsset>());
        filter.FolderPath = path;

        if (DeleteAssets(FindAssets(filter), errinfo))
        {
            DeleteEmptyFolder(path);
        }
    }

    static void _FindAssets(array_list<string>& paths, AssetFileNode* node, const AssetFilter& filter)
    {
        if (filter.FolderPath.empty() || node->Parent.lock()->AssetPath == filter.FolderPath)
        {
            if (!filter.WhiteList.empty())
            {
                if (std::ranges::contains(filter.WhiteList, node->GetAssetType()))
                {
                    paths.push_back(node->AssetPath);
                }
            }
            else if(!filter.BlackList.empty())
            {
                if (!std::ranges::contains(filter.BlackList, node->GetAssetType()))
                {
                    paths.push_back(node->AssetPath);
                }
            }
            else
            {
                paths.push_back(node->AssetPath);
            }
        }

        for (auto child : node->GetChildren())
        {
            _FindAssets(paths, child.get(), filter);
        }
    }
    array_list<string> AssetDatabase::FindAssets(const AssetFilter& filter)
    {
        array_list<string> ret;
        for (const auto& package : FileTree->GetChildren())
        {
            _FindAssets(ret, package.get(), filter);
        }
        return ret;
    }
    array_list<string> AssetDatabase::FindAssets(Type* type, string_view folderPath)
    {
        AssetFilter filter;
        filter.WhiteList.push_back(type);
        filter.WhiteList.push_back(type);
        filter.FolderPath = folderPath;
        return FindAssets(filter);
    }
    static bool _IsEmptyFolder(const AssetFileNodePtr& folderNode)
    {
        if (folderNode == nullptr)
        {
            return false;
        }

        for (const auto& child : folderNode->GetChildren())
        {
            if (!child->IsFolder || !_IsEmptyFolder(child))
            {
                return false;
            }
        }

        return true;
    }

    bool AssetDatabase::IsEmptyFolder(string_view path) noexcept
    {
        if (auto node = FileTree->Find(path))
        {
            return _IsEmptyFolder(node);
        }
        return false;
    }

    bool AssetDatabase::Rename(string_view srcAsset, string_view dstAsset)
    {
        namespace fs = std::filesystem;
        std::lock_guard lock(_AssetFileMutex());
        auto node = FileTree->Find(srcAsset);
        if (!node || node->IsFolder || !node->AssetMeta || FileTree->Find(dstAsset)) return false;
        auto folder = FileTree->Find(AssetPathToParentPath(dstAsset));
        if (!folder || !folder->IsFolder) return false;
        auto name = fs::path(jxcorlib::StrToU8Path(AssetPathToAssetName(dstAsset)));
        if (name.empty() || name.has_parent_path() || name == "." || name == "..") return false;

        auto meta_path = folder->PhysicsPath / name;
        meta_path += ".pmeta";
        auto source = AssetFiles(node->PhysicsPath);
        auto target = AssetFiles(meta_path);
        std::error_code error;
        for (const auto& file : target)
            if (fs::exists(file, error) || error) return false;

        size_t count = source.size();
        if (!fs::exists(source.back(), error))
        {
            if (error) return false;
            --count;
        }
        for (size_t index = 0; index < count; ++index)
        {
            fs::rename(source[index], target[index], error);
            if (!error) continue;
            Logger::Log("Failed to rename " + source[index].string() + ": " + error.message(), LogLevel::Error);
            while (index > 0)
            {
                --index;
                fs::rename(target[index], source[index], error);
                if (error) Logger::Log("Failed to restore " + source[index].string() + ": " + error.message(), LogLevel::Error);
            }
            return false;
        }

        const auto guid = node->AssetMeta->Guid;
        if (auto* loaded = PersistentManager::Find(guid)) loaded->GetBulkDataManager().Relocate(target.back());
        _AssetRegistry.at(node->GetPackageName()).AssetPathMapping.erase(guid);
        node->Parent.lock()->RemoveChild(node);
        node->PhysicsPath = meta_path;
        node->SetAssetPath(dstAsset);
        folder->AddChild(node);
        folder->Sort();
        _AssetRegistry[node->GetPackageName()].AssetPathMapping[guid] = node->AssetPath;
        return true;
    }

    void AssetDatabase::MarkDirty(const ObjectPtr<ObjectBase>& object) noexcept
    {
        for (const auto& root : FindAssetRoots(object)) _DirtyObjects().insert(root.Lock());
    }

    bool AssetDatabase::IsDirty(const ObjectPtr<ObjectBase>& object) noexcept
    {
        for (const auto& root : FindAssetRoots(object))
            if (_DirtyObjects().contains(root.Lock())) return true;
        return false;
    }
    bool AssetDatabase::IsDirtyHandle(const guid_t& asset) noexcept
    {
        auto& set = _DirtyObjects();
        auto isDirty = std::ranges::any_of(set, [asset](auto& obj) { return obj && obj->GetAssetGuid() == asset; });
        return isDirty;
    }

    Type* AssetFileNode::GetAssetType() const
    {
        if (IsFolder)
        {
            return cltypeof<FolderAsset>();
        }
        if (AssetMeta)
        {
            return AssemblyManager::GlobalFindType(AssetMeta->GetRootType());
        }
        return nullptr;
    }
    static void _OnPostEditChanged(ObjectBase* object)
    {
        if (auto asset = ptr_cast<ObjectBase>(object))
        {
            AssetDatabase::MarkDirty(ObjectPtr<ObjectBase>::FromHandle(asset->GetObjectHandle()));
        }
    }
    void AssetDatabase::Initialize()
    {
        IconPool = std::make_unique<PersistentTexturePool>();
        ThumbnailCacheInst = std::make_unique<ThumbnailCache>();

        FileTree = mksptr(new AssetFileNode);
        FileTree->IsFolder = true;
        FileTree->AssetName = AssetDatabase::FileTreeRootPath;
        FileTree->AssetPath = "";
        FileTree->IsCollapsed = true;

        Workspace::OnWorkspaceOpened += _OnWorkspaceOpened;
        RuntimeObjectManager::OnPostEditChanged += _OnPostEditChanged;
    }

    void AssetDatabase::Terminate()
    {
        Workspace::OnWorkspaceOpened -= _OnWorkspaceOpened;
        RuntimeObjectManager::OnPostEditChanged -= _OnPostEditChanged;
        IconPool.reset();
        ThumbnailCacheInst.reset();

        auto& set = _DirtyObjects();
        set.clear();

        decltype(_AssetRegistry){}.swap(_AssetRegistry);
    }

    void AssetDatabase::Refresh()
    {

    }

    static array_list<std::filesystem::path> _PackageSearchPaths;

    void AssetDatabase::AddProgramPackageSearchPath(const std::filesystem::path& path)
    {
        auto absPath = std::filesystem::absolute(path);
        _PackageSearchPaths.push_back(absPath);
    }

    static array_list<ProgramPackage> _ProgramPackages;

    void AssetDatabase::AddPackage(string_view packageName)
    {
        for (const auto& path : _PackageSearchPaths)
        {
            for (const auto& file : std::filesystem::directory_iterator(path))
            {
                if (file.is_directory() && file.path().filename() == packageName)
                {
                    ProgramPackage package;
                    package.Name = packageName;
                    package.Path = file.path().generic_string();
                    _ProgramPackages.push_back(package);
                    OnAddPackage(&package);
                }
            }
        }
    }

    std::filesystem::path AssetDatabase::GetPackagePhysicsPath(string_view packageName)
    {
        for (const auto& package : _ProgramPackages)
        {
            if (package.Name == packageName)
            {
                return package.Path;
            }
        }
        return {};
    }
    string AssetDatabase::GetPackageName(string_view assetPath)
    {
        const auto index = assetPath.find('/');
        return string{assetPath.substr(0, index)};
    }

    std::filesystem::path AssetDatabase::PackagePathToPhysicsPath(string_view packagePath)
    {
        const auto index = packagePath.find('/');
        if (index == string_view::npos) // root
        {
            return GetPackagePhysicsPath(packagePath);
        }
        const auto packageName = packagePath.substr(0, index);
        const auto path = jxcorlib::StrToU8Path(packagePath.substr(index + 1));
        return (GetPackagePhysicsPath(packageName) / path).generic_string();
    }
    string AssetDatabase::AssetPathToPackagePath(string_view assetPath)
    {
        const auto index = assetPath.find('/');
        auto packageName = assetPath.substr(0, index);
        string path;
        if(index != string_view::npos)
        {
            path += string{"/"};
            path += assetPath.substr(index + 1);
        }
        return string{packageName} + "/Assets" + path;
    }
    std::filesystem::path AssetDatabase::AssetPathToPhysicsPath(string_view assetPath)
    {
        return PackagePathToPhysicsPath(AssetPathToPackagePath(assetPath));
    }
    string AssetDatabase::AssetPathToAssetName(string_view assetPath)
    {
        auto index = assetPath.rfind('/');
        if (index != string_view::npos)
        {
            return string{assetPath.substr(index + 1)};
        }
        return string{assetPath};
    }
    string AssetDatabase::AssetPathToParentPath(string_view path)
    {
        auto index = path.rfind('/');
        if (index != string_view::npos)
        {
            return string{path.substr(0, index)};
        }
        return string{path};
    }
    bool AssetDatabase::IsFolderPath(string_view assetPath)
    {
        auto node = FileTree->Find(assetPath);
        if (node && node->IsFolder)
        {
            return true;
        }
        return false;
    }

    array_list<ProgramPackage> AssetDatabase::GetPackageInfos()
    {
        return _ProgramPackages;
    }


    void AssetDatabase::OnAddPackage(ProgramPackage* info)
    {
        std::shared_ptr<AssetFileNode> packageNode = FileTree->NewChild();
        packageNode->IsFolder = true;
        packageNode->PhysicsPath = info->Path / "Assets";
        packageNode->AssetName = info->Name;
        packageNode->AssetPath = info->Name;

        _Scan(packageNode, [](std::shared_ptr<AssetFileNode> node) {
            {
                if (node->IsFolder)
                    return;
                string packageName = node->GetPackageName();
                auto it = _AssetRegistry.find(packageName);
                if (it == _AssetRegistry.end())
                {
                    _AssetRegistry.insert({packageName, {}});
                }
                _AssetRegistry[packageName].AssetPathMapping[node->AssetMeta->Guid] = node->AssetPath;
            }
        });

    }
}
