#include "SerializeContext.h"
#include "BulkDataManager.h"
#include <stdexcept>

namespace pulsar
{
    bool BulkSerializer::Serialize(jxcorlib::ser::NodeAccessor node, BulkDataPtr& value)
    {
        if (!node.IsValid()) return false;
        if (node.IsWriting() && !value) { node.WriteNull(); return true; }
        if (node.IsReading() && node.IsNull()) { node.ReadNull(); value.reset(); return true; }
        try
        {
            if (node.IsWriting())
            {
                Register(value);
                node.Write(value->GetId().to_string());
                return true;
            }
            std::string text;
            BulkDataId id;
            if (!node.TryRead(text) || !BulkDataId::try_parse(text, id) || id.is_empty())
            { node.Fail(); return false; }
            auto resolved = Resolve(id);
            if (!resolved) { node.Fail(); return false; }
            value = std::move(resolved);
            return true;
        }
        catch (const std::exception&) { node.Fail(); return false; }
    }

    void AssetBulkSerializer::Register(const BulkDataPtr& value) { m_manager.Reference(value); }
    BulkDataPtr AssetBulkSerializer::Resolve(BulkDataId id)
    {
        auto data = m_manager.Get(id);
        if (data)
        {
            auto access = data->Read();
        }
        return data;
    }

    void CopyBulkSerializer::Register(const BulkDataPtr& value)
    {
        auto [found, inserted] = m_sources.emplace(value->GetId(), value);
        if (!inserted && found->second != value) throw std::invalid_argument("Duplicate bulk data ID");
    }

    BulkDataPtr CopyBulkSerializer::Resolve(BulkDataId id)
    {
        auto found = m_sources.find(id);
        if (found == m_sources.end()) return {};
        auto& copy = m_copies[id];
        if (!copy) copy = found->second->Clone();
        return copy;
    }
}
