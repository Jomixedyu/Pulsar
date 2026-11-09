#pragma once
#include <Pulsar/AssetObject.h>

namespace pulsar
{

    class AssetManager
    {
    public:
        virtual ObjectPtr<ObjectBase> LoadAssetAtPath(string_view path) = 0;
        
        virtual ObjectPtr<ObjectBase> LoadAssetById(guid_t id) = 0;

        template<baseof_objectbase T>
        inline ObjectPtr<T> LoadAssetById(guid_t id, bool allowException = false)
        {
            ObjectPtr<T> ptr = cast<T>(LoadAssetById(id));
            if (allowException && ptr == nullptr)
            {
               throw NullPointerException{};
            }
            return ptr;
        }

        template<baseof_objectbase T>
        inline ObjectPtr<T> LoadAsset(string_view path, bool allowException = false)
        {
            ObjectPtr<T> ptr = cast<T>(LoadAssetAtPath(path));
            if (allowException && ptr == nullptr)
            {
               throw NullPointerException{};
            }
            return ptr;
        }

        virtual ~AssetManager() = default;

        static AssetManager* Get();
    };

}