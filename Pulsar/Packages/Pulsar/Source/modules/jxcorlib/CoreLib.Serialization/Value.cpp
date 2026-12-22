#include "Value.h"
#include <stdexcept>

#include <algorithm>
#include <cmath>
#include <utility>

namespace jxcorlib::ser
{
    Value::Value() : m_value(nullptr) {}
    Value::~Value() = default;

    std::unique_ptr<Value> Value::Clone() const
    {
        auto result = std::make_unique<Value>();
        switch (GetType())
        {
        case ValueType::Null: break;
        case ValueType::Int: result->Set(std::get<int64_t>(m_value)); break;
        case ValueType::Unsigned: result->Set(std::get<uint64_t>(m_value)); break;
        case ValueType::Double: result->Set(std::get<double>(m_value)); break;
        case ValueType::Bool: result->Set(std::get<bool>(m_value)); break;
        case ValueType::String: result->Set(std::get<std::string>(m_value)); break;
        case ValueType::Object:
            result->SetObject();
            for (const auto& [name, value] : std::get<ObjectStorage>(m_value))
                result->AddField(name) = std::move(*value->Clone());
            break;
        case ValueType::Array:
            result->SetArray();
            result->Resize(GetSize());
            for (size_t index = 0; index < GetSize(); ++index)
                *result->At(index) = std::move(*At(index)->Clone());
            break;
        default: break;
        }
        return result;
    }

    void Value::Assign(const Value& other)
    {
        if (this != &other) *this = std::move(*other.Clone());
    }

    bool Value::Equals(const Value& other) const
    {
        const auto type = GetType();
        const auto otherType = other.GetType();
        if (type != otherType)
        {
            if (type == ValueType::Int && otherType == ValueType::Unsigned)
            {
                const auto number = std::get<int64_t>(m_value);
                return number >= 0 && static_cast<uint64_t>(number) == std::get<uint64_t>(other.m_value);
            }
            if (type == ValueType::Unsigned && otherType == ValueType::Int)
                return other.Equals(*this);
            if (type == ValueType::Double && (otherType == ValueType::Int || otherType == ValueType::Unsigned))
            {
                const double number = std::get<double>(m_value);
                if (!std::isfinite(number) || std::trunc(number) != number) return false;
                if (otherType == ValueType::Int)
                    return number >= -0x1p63 && number < 0x1p63 && static_cast<int64_t>(number) == std::get<int64_t>(other.m_value);
                return number >= 0 && number < 0x1p64 && static_cast<uint64_t>(number) == std::get<uint64_t>(other.m_value);
            }
            if (otherType == ValueType::Double && (type == ValueType::Int || type == ValueType::Unsigned))
                return other.Equals(*this);
            return false;
        }

        switch (type)
        {
        case ValueType::Null: return true;
        case ValueType::Int: return std::get<int64_t>(m_value) == std::get<int64_t>(other.m_value);
        case ValueType::Unsigned: return std::get<uint64_t>(m_value) == std::get<uint64_t>(other.m_value);
        case ValueType::Double: return std::get<double>(m_value) == std::get<double>(other.m_value);
        case ValueType::Bool: return std::get<bool>(m_value) == std::get<bool>(other.m_value);
        case ValueType::String: return std::get<std::string>(m_value) == std::get<std::string>(other.m_value);
        case ValueType::Object:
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
        case ValueType::Array:
            if (GetSize() != other.GetSize()) return false;
            for (size_t index = 0; index < GetSize(); ++index)
                if (!At(index)->Equals(*other.At(index))) return false;
            return true;
        default: return false;
        }
    }

    ValueType Value::GetType() const
    {
        switch (m_value.index())
        {
        case 0: return ValueType::Null;
        case 1: return ValueType::Int;
        case 2: return ValueType::Unsigned;
        case 3: return ValueType::Double;
        case 4: return ValueType::Bool;
        case 5: return ValueType::String;
        case 6: return ValueType::Object;
        case 7: return ValueType::Array;
        default: return ValueType::Invalid;
        }
    }

    void Value::SetNull() { m_value = nullptr; }
    void Value::Set(int64_t value) { m_value = value; }
    void Value::Set(uint64_t value) { m_value = value; }
    void Value::Set(double value) { m_value = value; }
    void Value::Set(bool value) { m_value = value; }
    void Value::Set(std::string value) { m_value = std::move(value); }
    void Value::SetObject() { m_value.emplace<ObjectStorage>(); }
    void Value::SetArray() { m_value.emplace<ArrayStorage>(); }

    bool Value::TryGet(int64_t& value) const
    {
        if (auto* v = std::get_if<int64_t>(&m_value)) { value = *v; return true; }
        return false;
    }

    bool Value::TryGet(uint64_t& value) const
    {
        if (auto* v = std::get_if<uint64_t>(&m_value)) { value = *v; return true; }
        return false;
    }

    bool Value::TryGet(double& value) const
    {
        if (auto* v = std::get_if<double>(&m_value)) { value = *v; return true; }
        return false;
    }

    bool Value::TryGet(bool& value) const
    {
        if (auto* v = std::get_if<bool>(&m_value)) { value = *v; return true; }
        return false;
    }

    bool Value::TryGet(std::string& value) const
    {
        if (auto* v = std::get_if<std::string>(&m_value)) { value = *v; return true; }
        return false;
    }

    const Value* Value::FindField(std::string_view name) const
    {
        const auto* object = std::get_if<ObjectStorage>(&m_value);
        if (!object) return nullptr;
        for (const auto& [key, value] : *object)
            if (key == name) return value.get();
        return nullptr;
    }

    Value* Value::FindField(std::string_view name)
    {
        return const_cast<Value*>(std::as_const(*this).FindField(name));
    }

    Value& Value::AddField(std::string_view name)
    {
        if (auto* existing = FindField(name)) return *existing;
        auto* object = std::get_if<ObjectStorage>(&m_value);
        if (!object) throw std::logic_error("Fields can only be added to an Object value");
        auto& field = object->emplace_back(std::string(name), std::make_unique<Value>());
        return *field.second;
    }

    bool Value::RemoveField(std::string_view name)
    {
        auto* object = std::get_if<ObjectStorage>(&m_value);
        if (!object) return false;
        const auto it = std::find_if(object->begin(), object->end(),
            [name](const auto& field) { return field.first == name; });
        if (it == object->end()) return false;
        object->erase(it);
        return true;
    }

    std::vector<std::string> Value::GetFieldNames() const
    {
        std::vector<std::string> names;
        const auto* object = std::get_if<ObjectStorage>(&m_value);
        if (!object) return names;
        names.reserve(object->size());
        for (const auto& [name, value] : *object) names.push_back(name);
        return names;
    }

    size_t Value::GetSize() const
    {
        const auto* array = std::get_if<ArrayStorage>(&m_value);
        return array ? array->size() : 0;
    }

    const Value* Value::At(size_t index) const
    {
        const auto* array = std::get_if<ArrayStorage>(&m_value);
        return array && index < array->size() ? (*array)[index].get() : nullptr;
    }

    Value* Value::At(size_t index)
    {
        return const_cast<Value*>(std::as_const(*this).At(index));
    }

    void Value::Resize(size_t size)
    {
        auto* array = std::get_if<ArrayStorage>(&m_value);
        if (!array) return;
        array->resize(size);
        for (auto& element : *array)
            if (!element) element = std::make_unique<Value>();
    }
}
