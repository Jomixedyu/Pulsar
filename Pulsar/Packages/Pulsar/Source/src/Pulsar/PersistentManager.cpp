#include "PersistentManager.h"
#include "Asset.h"
#include "SceneObject.h"

namespace pulsar
{
    namespace
    {
        auto& Assets()
        {
            static hash_map<guid_t, std::unique_ptr<Asset>> assets;
            return assets;
        }

        auto& RootGuids()
        {
            static hash_map<ObjectHandle, guid_t> guids;
            return guids;
        }
    }

    guid_t PersistentManager::GetAssetGuid(ObjectHandle handle) noexcept
    {
        auto found = RootGuids().find(handle);
        return found == RootGuids().end() ? guid_t{} : found->second;
    }

    void PersistentManager::Unregister(ObjectHandle handle)
    {
        auto found = RootGuids().find(handle);
        if (found == RootGuids().end()) return;
        const auto guid = found->second;
        RootGuids().erase(found);
        Assets().erase(guid);
    }

    bool PersistentManager::CanRegister(const Asset& asset)
    {
        const auto root = asset.GetRootObject();
        return asset.GetGuid() && !IsLoaded(asset.GetGuid()) && root && !root->IsPersistent() &&
            !root->HasObjectFlags(OF_Transient | OF_Destroying) && !cast<SceneObject>(root);
    }

    Asset* PersistentManager::Register(std::unique_ptr<Asset> asset)
    {
        if (!asset || !CanRegister(*asset)) return nullptr;
        const auto guid = asset->GetGuid();
        const auto root = asset->GetRootObject();
        auto* result = asset.get();
        Assets().emplace(guid, std::move(asset));
        RootGuids().emplace(root.GetHandle(), guid);
        return result;
    }

    Asset* PersistentManager::Find(guid_t guid)
    {
        auto found = Assets().find(guid);
        return found == Assets().end() ? nullptr : found->second.get();
    }

    array_list<ObjectPtr<ObjectBase>> PersistentManager::GetContainingAssets(ObjectHandle handle)
    {
        array_list<ObjectPtr<ObjectBase>> roots;
        for (const auto& [guid, asset] : Assets())
            if (asset->GetRootObject() && asset->GetLocalId(handle)) roots.push_back(asset->GetRootObject());
        return roots;
    }

    ObjectPtr<ObjectBase> PersistentManager::GetLoadedAssetByGuid(guid_t guid)
    {
        auto* asset = Find(guid);
        return asset ? asset->GetRootObject() : ObjectPtr<ObjectBase>{};
    }
}
