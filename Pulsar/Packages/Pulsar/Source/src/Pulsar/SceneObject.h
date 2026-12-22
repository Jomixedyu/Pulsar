#pragma once
#include "ObjectBase.h"
#include <CoreLib.Serialization/ReadWriteValue.h>

namespace pulsar
{
    class NodeCollection;

    class SceneObject : public ObjectBase
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::SceneObject, ObjectBase);
    public:
        virtual NodeCollection* GetOwnerNodeCollection() const = 0;
        AssetLocalId GetTemplateLocalId() const { return m_templateLocalId; }
        bool IsTemplateInstance() const { return m_templateLocalId != 0; }
        void ClearTemplateLocalId() { m_templateLocalId = {}; }
    protected:
        CORELIB_REFL_DECL_FIELD(m_templateLocalId);
        AssetLocalId m_templateLocalId{};
    };

    template<typename T, bool Strong>
    void RemoveMissingSceneObjects(List_sp<BasicObjectPtr<T, Strong>>& objects)
    {
        if (!objects) objects = mksptr(new List<BasicObjectPtr<T, Strong>>);
        std::erase_if(*objects, [](const auto& object) { return !object; });
    }

    template<typename T>
    void SerializeSceneObjectList(ser::NodeAccessor node, std::string_view name, List_sp<ObjectPtr<T>>& objects)
    {
        if (node.IsReading())
        {
            ser::Field(node, name, objects);
            RemoveMissingSceneObjects(objects);
            return;
        }
        auto saved = mksptr(new List<ObjectPtr<T>>);
        for (const auto& object : *objects)
            if (object && !object->HasObjectFlags(OF_Transient)) saved->push_back(object);
        ser::Field(node, name, saved);
    }
}
