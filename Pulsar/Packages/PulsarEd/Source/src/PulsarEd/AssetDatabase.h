#pragma once
#include "Assembly.h"
#include "Common/FileTreeNode.hpp"
#include "Common/PersistentTexturePool.h"
#include "Common/ThumbnailCache.h"
#include "Workspace.h"
#include <Pulsar/AssetObject.h>
#include <filesystem>

CORELIB_DECL_LIST(pulsared::string);
CORELIB_DECL_LIST(pulsared::guid_t);


namespace pulsared
{
    class AssetMetaData : public Object
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsared, pulsared::AssetMetaData, Object);

    public:
        CORELIB_REFL_DECL_FIELD(Type);
        string Type;

        CORELIB_REFL_DECL_FIELD(Guid);
        guid_t Guid;

        CORELIB_REFL_DECL_FIELD(Dependencies)
        List_sp<guid_t> Dependencies;

        CORELIB_REFL_DECL_FIELD(WeakDependencies);
        List_sp<guid_t> WeakDependencies;

        CORELIB_REFL_DECL_FIELD(ExtraFiles);
        List_sp<string> ExtraFiles;

        CORELIB_REFL_DECL_FIELD(Tags);
        List_sp<string> Tags;
    };

    CORELIB_DECL_SHORTSPTR(AssetMetaData);

    struct AssetFileNode : public FileTreeNode<AssetFileNode>
    {
    public:
        AssetMetaData_sp AssetMeta;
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

        static ObjectPtr<ObjectBase> LoadAssetAtPath(string_view path);
        static ObjectPtr<ObjectBase> LoadAssetById(guid_t id);
        static bool ExistsAssetPath(string_view path);
        static string GetPathByGuid(guid_t id);
        static string GetPathByAsset(const ObjectPtrBase& asset);
        static guid_t GetGuidByPath(string_view path);
        static string GetUniquePath(string_view path);

        static bool ExistsAsset(const ObjectPtr<ObjectBase>& asset);
        static void ReloadAsset(guid_t id);
        static void Save(const ObjectPtr<ObjectBase>& asset);
        static void SaveAll();
        // format. Remove after the serialization migration is done.
        static void NewAsset(string_view folderPath, string_view assetName, Type* assetType);
        static bool CreateAsset(const ObjectPtr<ObjectBase>& asset, string_view path);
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
        static bool IsDirty(const ObjectPtr<ObjectBase>& asset) noexcept;
        static bool IsDirtyHandle(const guid_t& asset) noexcept;
        static void ResolveDirty(const ObjectPtr<ObjectBase>& asset) noexcept;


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
