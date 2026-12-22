#pragma once
#include "NodeAccessor.h"
#include <CoreLib/TypeHandle.h>
#include <CoreLib/Enum.h>
#include <CoreLib/Guid.h>

#include <concepts>
#include <string>
#include <vector>

namespace jxcorlib::ser
{
    // ReadWriteValue(node, data) is the type-layout customization point.
    // Write an overload next to the type in its own namespace.
    void ReadWriteValue(NodeAccessor node, Object& value);
    bool ReadWriteValue(NodeAccessor node, SPtr<Object>& value, Type* fieldType);

    template<typename T> requires std::derived_from<T, Object>
    void ReadWriteValue(NodeAccessor node, SPtr<T>& value)
    {
        SPtr<Object> dynamicValue = value;
        ReadWriteValue(node, dynamicValue, cltypeof<T>());
        if (node.IsValid()) value = sptr_cast<T>(dynamicValue);
    }

    bool Field(NodeAccessor node, std::string_view name, SPtr<Object>& value, Type* fieldType);

    template<typename T>
    bool Field(NodeAccessor node, std::string_view name, T& value)
    {
        auto field = node.Field(name);
        if (!field.IsValid()) return false;
        ReadWriteValue(field, value);
        return field.IsValid();
    }

    void ReadWriteValue(NodeAccessor node, bool& v);

    void ReadWriteValue(NodeAccessor node, int8_t& v);
    void ReadWriteValue(NodeAccessor node, uint8_t& v);
    void ReadWriteValue(NodeAccessor node, int16_t& v);
    void ReadWriteValue(NodeAccessor node, uint16_t& v);
    void ReadWriteValue(NodeAccessor node, int32_t& v);
    void ReadWriteValue(NodeAccessor node, uint32_t& v);
    void ReadWriteValue(NodeAccessor node, int64_t& v);
    void ReadWriteValue(NodeAccessor node, uint64_t& v);

    void ReadWriteValue(NodeAccessor node, float& v);
    void ReadWriteValue(NodeAccessor node, double& v);
    void ReadWriteValue(NodeAccessor node, std::string& v);
    void ReadWriteValue(NodeAccessor node, index_string& v);
    void ReadWriteValue(NodeAccessor node, guid_t& v);

    template<typename T>
    void ReadWriteValue(NodeAccessor node, std::vector<T>& v)
    {
        size_t count = v.size();
        if (!node.PrepareArray(count)) return;

        if (node.IsReading())
        {
            std::vector<T> parsed(count);
            for (size_t i = 0; i < count; ++i)
            {
                ReadWriteValue(node.Element(i), parsed[i]);
            }
            v = std::move(parsed);
        }
        else
        {
            for (size_t i = 0; i < count; ++i)
                ReadWriteValue(node.Element(i), v[i]);
        }
    }

    template<typename T> requires std::is_enum_v<T>
    void ReadWriteValue(NodeAccessor node, T& v)
    {
        using BoxingT = get_boxing_type_t<T>;
        if (node.IsWriting())
        {
            node.Write(BoxingT::StaticFindName(v));
            return;
        }

        if (node.Type() == ValueType::String)
        {
            std::string text;
            uint32_t number = 0;
            if (node.TryRead(text) && Enum::StaticTryParse(cltypeof<BoxingT>(), text, &number))
                v = static_cast<T>(number);
        }
        else if (node.Type() == ValueType::Int)
        {
            int64_t number = 0;
            if (node.TryRead(number)) v = static_cast<T>(number);
        }
        else if (node.Type() == ValueType::Unsigned)
        {
            uint64_t number = 0;
            if (node.TryRead(number)) v = static_cast<T>(number);
        }
    }
}

namespace jxcorlib
{
    void ReadWriteValue(ser::NodeAccessor node, TypeHandle& v);
}
