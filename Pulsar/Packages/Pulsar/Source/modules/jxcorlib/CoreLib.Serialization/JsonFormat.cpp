#include "JsonFormat.h"
#include "json.hpp"

namespace jxcorlib::ser::json
{
    namespace
    {
        std::unique_ptr<Value> ImportValue(const nlohmann::json& value)
        {
            auto result = std::make_unique<Value>();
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
                    result->AddField(it.key()) = std::move(*ImportValue(it.value()));
            }
            return result;
        }

        nlohmann::json ExportValue(const Value& value)
        {
            switch (value.GetType())
            {
            case ValueType::Null:
                return nullptr;
            case ValueType::Int:
            {
                int64_t v;
                value.TryGet(v);
                return v;
            }
            case ValueType::Unsigned:
            {
                uint64_t v;
                value.TryGet(v);
                return v;
            }
            case ValueType::Double:
            {
                double v;
                value.TryGet(v);
                return v;
            }
            case ValueType::Bool:
            {
                bool v;
                value.TryGet(v);
                return v;
            }
            case ValueType::String:
            {
                std::string v;
                value.TryGet(v);
                return v;
            }
            case ValueType::Object:
            {
                auto result = nlohmann::json::object();
                for (const auto& name : value.GetFieldNames())
                    result[name] = ExportValue(*value.FindField(name));
                return result;
            }
            case ValueType::Array:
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

    std::unique_ptr<Value> Parse(std::string_view text)
    {
        auto json = nlohmann::json::parse(text, nullptr, false);
        if (json.is_discarded()) return {};
        return ImportValue(json);
    }

    std::string Stringify(const Value& value, bool readable)
    {
        return ExportValue(value).dump(readable ? 4 : -1);
    }
}
