#include "JsonFormat.h"
#include "json.hpp"

#include <cassert>

namespace jxcorlib::ser::json
{
    namespace
    {
        std::unique_ptr<ArchiveValue> ImportValue(const nlohmann::json& value)
        {
            auto result = std::make_unique<ArchiveValue>();
            if (value.is_null())
            {
                result->SetNull();
            }
            else if (value.is_boolean())
            {
                result->Set(value.get<bool>());
            }
            else if (value.is_number_unsigned())
            {
                result->Set(value.get<uint64_t>());
            }
            else if (value.is_number_integer())
            {
                result->Set(value.get<int64_t>());
            }
            else if (value.is_number_float())
            {
                result->Set(value.get<double>());
            }
            else if (value.is_string())
            {
                result->Set(value.get<std::string>());
            }
            else if (value.is_array())
            {
                result->SetArray();
                result->Resize(value.size());
                for (size_t i = 0; i < value.size(); ++i)
                {
                    auto imported = ImportValue(value[i]);
                    *result->At(i) = std::move(*imported);
                }
            }
            else if (value.is_object())
            {
                result->SetObject();
                for (auto it = value.begin(); it != value.end(); ++it)
                    *result->CreateField(it.key()) = std::move(*ImportValue(it.value()));
            }
            return result;
        }

        nlohmann::json ExportValue(const ArchiveValue& value)
        {
            switch (value.GetType())
            {
            case ArchiveValueType::Null:
                return nullptr;
            case ArchiveValueType::Int:
            {
                int64_t v;
                value.TryGet(v);
                return v;
            }
            case ArchiveValueType::Unsigned:
            {
                uint64_t v;
                value.TryGet(v);
                return v;
            }
            case ArchiveValueType::Double:
            {
                double v;
                value.TryGet(v);
                return v;
            }
            case ArchiveValueType::Bool:
            {
                bool v;
                value.TryGet(v);
                return v;
            }
            case ArchiveValueType::String:
            {
                std::string v;
                value.TryGet(v);
                return v;
            }
            case ArchiveValueType::Object:
            {
                auto result = nlohmann::json::object();
                for (const auto& name : value.GetFieldNames())
                    result[name] = ExportValue(*value.FindField(name));
                return result;
            }
            case ArchiveValueType::Array:
            {
                auto result = nlohmann::json::array();
                for (size_t i = 0; i < value.GetSize(); ++i)
                    result.push_back(ExportValue(*value.At(i)));
                return result;
            }
            default:
                return nullptr;
            }
        }
    }

    std::unique_ptr<ArchiveValue> Parse(std::string_view text)
    {
        try
        {
            return ImportValue(nlohmann::json::parse(text));
        }
        catch (...)
        {
            assert(false && "Failed to parse JSON archive");
            throw;
        }
    }

    std::string Stringify(const ArchiveValue& value, bool readable)
    {
        return ExportValue(value).dump(readable ? 4 : -1);
    }
}
