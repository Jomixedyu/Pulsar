#include "ArchiveValue.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace jxcorlib::ser
{
    ArchiveValue::ArchiveValue() : m_value(nullptr) {}
    ArchiveValue::~ArchiveValue() = default;

    std::unique_ptr<ArchiveValue> ArchiveValue::Clone() const
    {
        auto result = std::make_unique<ArchiveValue>();
        switch (GetType())
        {
        case ArchiveValueType::Null: break;
        case ArchiveValueType::Int: result->Set(std::get<int64_t>(m_value)); break;
        case ArchiveValueType::Unsigned: result->Set(std::get<uint64_t>(m_value)); break;
        case ArchiveValueType::Double: result->Set(std::get<double>(m_value)); break;
        case ArchiveValueType::Bool: result->Set(std::get<bool>(m_value)); break;
        case ArchiveValueType::String: result->Set(std::get<std::string>(m_value)); break;
        case ArchiveValueType::Object:
            result->SetObject();
            for (const auto& [name, value] : std::get<ObjectStorage>(m_value))
                *result->CreateField(name) = std::move(*value->Clone());
            break;
        case ArchiveValueType::Array:
            result->SetArray();
            result->Resize(GetSize());
            for (size_t index = 0; index < GetSize(); ++index)
                *result->At(index) = std::move(*At(index)->Clone());
            break;
        default: break;
        }
        return result;
    }

    void ArchiveValue::Assign(const ArchiveValue& other)
    {
        if (this != &other) *this = std::move(*other.Clone());
    }

    bool ArchiveValue::Equals(const ArchiveValue& other) const
    {
        const auto type = GetType();
        const auto otherType = other.GetType();
        if (type != otherType)
        {
            if (type == ArchiveValueType::Int && otherType == ArchiveValueType::Unsigned)
            {
                const auto number = std::get<int64_t>(m_value);
                return number >= 0 && static_cast<uint64_t>(number) == std::get<uint64_t>(other.m_value);
            }
            if (type == ArchiveValueType::Unsigned && otherType == ArchiveValueType::Int)
                return other.Equals(*this);
            if (type == ArchiveValueType::Double && (otherType == ArchiveValueType::Int || otherType == ArchiveValueType::Unsigned))
            {
                const double number = std::get<double>(m_value);
                if (!std::isfinite(number) || std::trunc(number) != number) return false;
                if (otherType == ArchiveValueType::Int)
                    return number >= -0x1p63 && number < 0x1p63 && static_cast<int64_t>(number) == std::get<int64_t>(other.m_value);
                return number >= 0 && number < 0x1p64 && static_cast<uint64_t>(number) == std::get<uint64_t>(other.m_value);
            }
            if (otherType == ArchiveValueType::Double && (type == ArchiveValueType::Int || type == ArchiveValueType::Unsigned))
                return other.Equals(*this);
            return false;
        }

        switch (type)
        {
        case ArchiveValueType::Null: return true;
        case ArchiveValueType::Int: return std::get<int64_t>(m_value) == std::get<int64_t>(other.m_value);
        case ArchiveValueType::Unsigned: return std::get<uint64_t>(m_value) == std::get<uint64_t>(other.m_value);
        case ArchiveValueType::Double: return std::get<double>(m_value) == std::get<double>(other.m_value);
        case ArchiveValueType::Bool: return std::get<bool>(m_value) == std::get<bool>(other.m_value);
        case ArchiveValueType::String: return std::get<std::string>(m_value) == std::get<std::string>(other.m_value);
        case ArchiveValueType::Object:
        {
            const auto& fields = std::get<ObjectStorage>(m_value);
            if (fields.size() != std::get<ObjectStorage>(other.m_value).size()) return false;
            for (const auto& [name, value] : fields)
            {
                const auto* otherValue = other.FindField(name);
                if (!otherValue || !value->Equals(*otherValue)) return false;
            }
            return true;
        }
        case ArchiveValueType::Array:
            if (GetSize() != other.GetSize()) return false;
            for (size_t index = 0; index < GetSize(); ++index)
                if (!At(index)->Equals(*other.At(index))) return false;
            return true;
        default: return false;
        }
    }

    ArchiveValueType ArchiveValue::GetType() const
    {
        switch (m_value.index())
        {
        case 0: return ArchiveValueType::Null;
        case 1: return ArchiveValueType::Int;
        case 2: return ArchiveValueType::Unsigned;
        case 3: return ArchiveValueType::Double;
        case 4: return ArchiveValueType::Bool;
        case 5: return ArchiveValueType::String;
        case 6: return ArchiveValueType::Object;
        case 7: return ArchiveValueType::Array;
        default: return ArchiveValueType::Invalid;
        }
    }

    void ArchiveValue::SetNull() { m_value = nullptr; }
    void ArchiveValue::Set(int64_t value) { m_value = value; }
    void ArchiveValue::Set(uint64_t value) { m_value = value; }
    void ArchiveValue::Set(double value) { m_value = value; }
    void ArchiveValue::Set(bool value) { m_value = value; }
    void ArchiveValue::Set(std::string value) { m_value = std::move(value); }
    void ArchiveValue::SetObject() { m_value.emplace<ObjectStorage>(); }
    void ArchiveValue::SetArray() { m_value.emplace<ArrayStorage>(); }

    bool ArchiveValue::TryGet(int64_t& value) const
    {
        if (auto* v = std::get_if<int64_t>(&m_value)) { value = *v; return true; }
        return false;
    }

    bool ArchiveValue::TryGet(uint64_t& value) const
    {
        if (auto* v = std::get_if<uint64_t>(&m_value)) { value = *v; return true; }
        return false;
    }

    bool ArchiveValue::TryGet(double& value) const
    {
        if (auto* v = std::get_if<double>(&m_value)) { value = *v; return true; }
        return false;
    }

    bool ArchiveValue::TryGet(bool& value) const
    {
        if (auto* v = std::get_if<bool>(&m_value)) { value = *v; return true; }
        return false;
    }

    bool ArchiveValue::TryGet(std::string& value) const
    {
        if (auto* v = std::get_if<std::string>(&m_value)) { value = *v; return true; }
        return false;
    }

    const ArchiveValue* ArchiveValue::FindField(std::string_view name) const
    {
        const auto* object = std::get_if<ObjectStorage>(&m_value);
        if (!object) return nullptr;
        for (const auto& [key, value] : *object)
            if (key == name) return value.get();
        return nullptr;
    }

    ArchiveValue* ArchiveValue::FindField(std::string_view name)
    {
        return const_cast<ArchiveValue*>(std::as_const(*this).FindField(name));
    }

    ArchiveValue* ArchiveValue::CreateField(std::string_view name)
    {
        if (auto* existing = FindField(name)) return existing;
        auto* object = std::get_if<ObjectStorage>(&m_value);
        if (!object) return nullptr;
        auto& field = object->emplace_back(std::string(name), std::make_unique<ArchiveValue>());
        return field.second.get();
    }

    bool ArchiveValue::RemoveField(std::string_view name)
    {
        auto* object = std::get_if<ObjectStorage>(&m_value);
        if (!object) return false;
        const auto it = std::find_if(object->begin(), object->end(),
            [name](const auto& field) { return field.first == name; });
        if (it == object->end()) return false;
        object->erase(it);
        return true;
    }

    std::vector<std::string> ArchiveValue::GetFieldNames() const
    {
        std::vector<std::string> names;
        const auto* object = std::get_if<ObjectStorage>(&m_value);
        if (!object) return names;
        names.reserve(object->size());
        for (const auto& [name, value] : *object) names.push_back(name);
        return names;
    }

    size_t ArchiveValue::GetSize() const
    {
        const auto* array = std::get_if<ArrayStorage>(&m_value);
        return array ? array->size() : 0;
    }

    const ArchiveValue* ArchiveValue::At(size_t index) const
    {
        const auto* array = std::get_if<ArrayStorage>(&m_value);
        return array && index < array->size() ? (*array)[index].get() : nullptr;
    }

    ArchiveValue* ArchiveValue::At(size_t index)
    {
        return const_cast<ArchiveValue*>(std::as_const(*this).At(index));
    }

    void ArchiveValue::Resize(size_t size)
    {
        auto* array = std::get_if<ArrayStorage>(&m_value);
        if (!array) return;
        array->resize(size);
        for (auto& element : *array)
            if (!element) element = std::make_unique<ArchiveValue>();
    }
}
