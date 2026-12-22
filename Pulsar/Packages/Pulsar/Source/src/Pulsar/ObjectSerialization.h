#pragma once
#include <Pulsar/ObjectBase.h>
#include <Pulsar/SerializeContext.h>

namespace pulsar
{
    using ObjectTable = hash_map<ObjectHandle, RCPtr<ObjectBase>>;

    bool CopyObjectGraph(const ObjectPtrBase& root, ObjectTable& remap);
    RCPtr<ObjectBase> InstantiateAsset(const ObjectPtrBase& object);
    template<baseof_objectbase T, bool Strong>
    RCPtr<T> InstantiateAsset(const BasicObjectPtr<T, Strong>& object)
    {
        if constexpr (Strong) return cast<T>(InstantiateAsset(static_cast<const RCPtrBase&>(object).Weak()));
        else return cast<T>(InstantiateAsset(static_cast<const ObjectPtrBase&>(object)));
    }
}
