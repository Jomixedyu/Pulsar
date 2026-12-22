#pragma once
#include <Pulsar/ObjectBase.h>

namespace pulsar
{
    class PersistentManager final
    {
        friend class RuntimeObjectManager;
    public:
        static guid_t GetAssetGuid(ObjectHandle handle) noexcept;
        static bool CanRegister(const Asset& asset);
        static Asset* Register(std::unique_ptr<Asset> asset);
        static Asset* Find(guid_t guid);
        static array_list<ObjectPtr<ObjectBase>> GetContainingAssets(ObjectHandle handle);
        static ObjectPtr<ObjectBase> GetLoadedAssetByGuid(guid_t guid);
        static bool IsLoaded(guid_t guid) { return Find(guid) != nullptr; }
        template<typename T>
        static ObjectPtr<T> GetLoadedAssetByGuid(guid_t guid) { return cast<T>(GetLoadedAssetByGuid(guid)); }
    private:
        static void Unregister(ObjectHandle handle);
    };
}
