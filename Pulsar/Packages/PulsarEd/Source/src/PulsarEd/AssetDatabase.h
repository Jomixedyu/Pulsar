#pragma once
#include "Assembly.h"
#include "Common/FileTreeNode.hpp"
#include "Common/PersistentTexturePool.h"
#include "Common/ThumbnailCache.h"
#include "Workspace.h"
#include <Pulsar/Asset.h>
#include <filesystem>

CORELIB_DECL_LIST(pulsared::string);
CORELIB_DECL_LIST(pulsared::guid_t);


namespace pulsared
{
    SPtr<AssetMetaData> ReadAssetMeta(const std::filesystem::path& path);

    struct AssetFileNode : public FileTreeNode<AssetFileNode>
    {
    public:
        SPtr<AssetMetaData> AssetMeta;
        bool IsSelected = false;
        bool IsCollapsed = false;

        string GetPackageName() const { return GetRootName(); }
        Type* GetAssetType() const;
    };
    using AssetFileNodePtr = std::shared_ptr<AssetFileNode>;

    class FolderAsset : public Object
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsared, pulsared::FolderAsset, Object);
        CORELIB_CLASS_ATTR(new AssetIconAttribute("PulsarEd/Icons/folder.png"));
    public:
    };

    // PackagePath : Engine/Layout/xxx  (Engine/Layout/xxx)
    // AssetPath   : Engine/Material/xxx (Engine/AssetsMaterial/xxx)
    // PhysicsPath

    struct AssetFilter
    {
        array_list<Type*> WhiteList;
        array_list<Type*> BlackList;
        string FolderPath;
    };
    class AssetDatabase
    {
    public:
        static void Initialize();
        static void Refresh();
        static void Terminate();

        static void AddProgramPackageSearchPath(const std::filesystem::path& path);
        static void AddPackage(string_view packageName);
        static std::filesystem::path GetPackagePhysicsPath(string_view packageName);
        static string GetPackageName(string_view assetPath);

        static std::filesystem::path PackagePathToPhysicsPath(string_view packagePath);
        static string AssetPathToPackagePath(string_view assetPath);
        static std::filesystem::path AssetPathToPhysicsPath(string_view assetPath);
        static string AssetPathToAssetName(string_view assetPath);
        static string AssetPathToParentPath(string_view path);
        static bool IsFolderPath(string_view assetPath);

        static array_list<ProgramPackage> GetPackageInfos();

        static RCPtr<ObjectBase> LoadAssetAtPath(string_view path);
        static RCPtr<ObjectBase> LoadAssetById(guid_t id);
        static bool ExistsAssetPath(string_view path);
        static string GetPathByGuid(guid_t id);
        static string GetPathByAsset(const ObjectPtrBase& asset);
        static string GetPathByAsset(const RCPtrBase& asset) { return GetPathByAsset(asset.Weak()); }
        static guid_t GetGuidByPath(string_view path);
        static string GetUniquePath(string_view path);

        static bool ExistsAsset(const ObjectPtr<ObjectBase>& asset);
        static bool ExistsAsset(const RCPtrBase& asset) { return ExistsAsset(asset.Weak()); }
        static bool Save(const ObjectPtr<ObjectBase>& asset);
        static bool Save(const RCPtrBase& asset) { return Save(asset.Weak()); }
        static void SaveAll();
        static void CreateAsset(string_view folderPath, string_view assetName, Type* assetType);
        static bool CreateAsset(const ObjectPtr<ObjectBase>& asset, string_view path);
        static bool CreateAsset(const RCPtrBase& asset, string_view path) { return CreateAsset(asset.Weak(), path); }
        // Delete assets without folder
        static bool DeleteAssets(const array_list<string>& assetPaths, array_list<string>* errinfo = nullptr);
        // Only empty folders can be deleted
        static void DeleteEmptyFolder(string_view path);
        static void DeleteFolder(string_view path, array_list<string>* errinfo = nullptr);

        static array_list<string> FindAssets(const AssetFilter& filter);
        static array_list<string> FindAssets(Type* type, string_view folderPath = {});
        static bool IsEmptyFolder(string_view path) noexcept;

        static bool Rename(string_view srcAsset, string_view dstAsset);

        static void MarkDirty(const ObjectPtr<ObjectBase>& asset) noexcept;
        static void MarkDirty(const RCPtrBase& asset) noexcept { MarkDirty(asset.Weak()); }
        static bool IsDirty(const ObjectPtr<ObjectBase>& asset) noexcept;
        static bool IsDirty(const RCPtrBase& asset) noexcept { return IsDirty(asset.Weak()); }
        static bool IsDirtyHandle(const guid_t& asset) noexcept;
        static void ResolveDirty(const ObjectPtr<ObjectBase>& asset) noexcept;
        static void ResolveDirty(const RCPtrBase& asset) noexcept { ResolveDirty(asset.Weak()); }


        static inline const char* FileTreeRootPath = "Packages";

        static inline Function<bool, string_view, array_list<string>*> OnRequestDeleteAsset;
        static inline Action<string_view> OnDeletedAsset;

        static inline Function<bool, ObjectPtr<ObjectBase>> OnRequestSaveAsset;
        static inline Action<ObjectPtr<ObjectBase>> OnSavedAsset;

        static inline Function<bool, ObjectPtr<ObjectBase>, string_view> OnRequestCreateAsset;
        static inline Action<ObjectPtr<ObjectBase>> OnCreatedAsset;

        static inline std::shared_ptr<AssetFileNode> FileTree;
        static inline std::unique_ptr<PersistentTexturePool> IconPool;
        static inline std::unique_ptr<pulsared::ThumbnailCache> ThumbnailCacheInst;

    protected:
        static void OnAddPackage(ProgramPackage* package);
    };


}
