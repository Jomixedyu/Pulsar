#pragma once
#include <CoreLib.Serialization/NodeAccessor.h>
#include <Pulsar/BulkData.h>
#include <Pulsar/ObjectBase.h>
#include <unordered_map>
#include <utility>

namespace pulsar
{
    class BulkDataManager;

    class BulkSerializer
    {
    public:
        virtual ~BulkSerializer() = default;
        bool Serialize(jxcorlib::ser::NodeAccessor node, BulkDataPtr& value);

    protected:
        virtual void Register(const BulkDataPtr& value) = 0;
        virtual BulkDataPtr Resolve(BulkDataId id) = 0;
    };

    class AssetBulkSerializer final : public BulkSerializer
    {
    public:
        explicit AssetBulkSerializer(BulkDataManager& manager) : m_manager(manager) {}

    protected:
        void Register(const BulkDataPtr& value) override;
        BulkDataPtr Resolve(BulkDataId id) override;

    private:
        BulkDataManager& m_manager;
    };

    class CopyBulkSerializer final : public BulkSerializer
    {
    protected:
        void Register(const BulkDataPtr& value) override;
        BulkDataPtr Resolve(BulkDataId id) override;

    private:
        std::unordered_map<BulkDataId, BulkDataPtr> m_sources;
        std::unordered_map<BulkDataId, BulkDataPtr> m_copies;
    };

    class IEmbeddedObjectWriter
    {
    public:
        virtual ~IEmbeddedObjectWriter() = default;
        virtual void WriteEmbedded(ser::NodeAccessor node, ObjectBase* object) = 0;
    };

    class SerializeContext final
    {
    public:
        SerializeContext(ser::NodeAccessor node, BulkSerializer& bulk, IEmbeddedObjectWriter* embedded = nullptr)
            : Node(std::move(node)), Bulk(bulk), m_embedded(embedded) {}

        bool BulkField(std::string_view name, BulkDataPtr& value) { return Bulk.Serialize(Node.Field(name), value); }
        SerializeContext At(ser::NodeAccessor node) const { return SerializeContext(std::move(node), Bulk, m_embedded); }

        template<typename T, bool Strong>
        bool EmbeddedField(std::string_view name, BasicObjectPtr<T, Strong>& value)
        {
            return EmbeddedValue(Node.Field(name), value);
        }

        template<typename T, bool Strong>
        bool EmbeddedField(std::string_view name, array_list<BasicObjectPtr<T, Strong>>& values)
        {
            return EmbeddedArray(Node.Field(name), values);
        }

        template<typename T, bool Strong>
        bool EmbeddedField(std::string_view name, List_sp<BasicObjectPtr<T, Strong>>& values)
        {
            auto field = Node.Field(name);
            if (!field.IsValid()) return false;
            if (field.IsWriting() && !values) { field.WriteNull(); return true; }
            if (field.IsReading() && field.IsNull()) { values.reset(); return true; }
            if (!values) values = mksptr(new List<BasicObjectPtr<T, Strong>>);
            return EmbeddedArray<T, Strong>(field, *values);
        }

        ser::NodeAccessor Node;
        BulkSerializer& Bulk;

    private:
        template<typename T, bool Strong>
        bool EmbeddedValue(ser::NodeAccessor node, BasicObjectPtr<T, Strong>& value)
        {
            if (!node.IsValid()) return false;
            if (node.IsWriting())
            {
                if (!value || value->HasObjectFlags(OF_Transient | OF_Destroying)) node.WriteNull();
                else if (m_embedded) m_embedded->WriteEmbedded(node, value.GetPtr());
                else node.Fail();
            }
            else if (node.IsNull()) value.Reset();
            else
            {
                if (node.Type() != ser::ValueType::Int && node.Type() != ser::ValueType::Unsigned)
                {
                    node.Fail();
                    return false;
                }
                BasicObjectPtr<T, Strong> object;
                ReadWriteValue(node, object);
                if (!object) node.Fail();
                else value = object;
            }
            return !node.HasError();
        }

        template<typename T, bool Strong>
        bool EmbeddedArray(ser::NodeAccessor node, array_list<BasicObjectPtr<T, Strong>>& values)
        {
            if (!node.IsValid()) return false;
            size_t count = node.IsWriting() ? values.size() : 0;
            if (!node.PrepareArray(count)) { node.Fail(); return false; }
            if (node.IsWriting())
            {
                size_t index = 0;
                for (auto& object : values)
                {
                    if (object && object->HasObjectFlags(OF_Transient | OF_Destroying)) continue;
                    if (!EmbeddedValue(node.Element(index++), object)) return false;
                }
                if (index != count) node.PrepareArray(index);
            }
            else
            {
                array_list<BasicObjectPtr<T, Strong>> parsed(count);
                for (size_t index = 0; index < count; ++index)
                    if (!EmbeddedValue(node.Element(index), parsed[index])) return false;
                values = std::move(parsed);
            }
            return true;
        }

        IEmbeddedObjectWriter* m_embedded;
    };
}
