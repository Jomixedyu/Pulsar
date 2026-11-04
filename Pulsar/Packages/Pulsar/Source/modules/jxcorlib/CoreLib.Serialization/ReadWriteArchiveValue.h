#pragma once
#include "Archive.h"
#include <CoreLib/TypeHandle.h>
#include <CoreLib/Enum.h>

#include <concepts>
#include <string>
#include <vector>

namespace jxcorlib::ser
{
    // ReadWriteArchiveValue(archive, data) is the type-layout customization point.
    // Write an overload next to the type in its own namespace.
    void ReadWriteArchiveValue(Archive ar, Object& value);
    bool ReadWriteArchiveValue(Archive ar, SPtr<Object>& value, Type* fieldType);

    template<typename T> requires std::derived_from<T, Object>
    void ReadWriteArchiveValue(Archive ar, SPtr<T>& value)
    {
        SPtr<Object> dynamicValue = value;
        ReadWriteArchiveValue(ar, dynamicValue, cltypeof<T>());
        if (ar.IsValid()) value = sptr_cast<T>(dynamicValue);
    }

    bool ArchiveField(Archive ar, std::string_view name, SPtr<Object>& value, Type* fieldType);

    template<typename T>
    bool ArchiveField(Archive ar, std::string_view name, T& value)
    {
        auto field = ar.Field(name);
        if (!field.IsValid()) return false;
        ReadWriteArchiveValue(field, value);
        return field.IsValid();
    }

    void ReadWriteArchiveValue(Archive ar, bool& v);

    void ReadWriteArchiveValue(Archive ar, int8_t& v);
    void ReadWriteArchiveValue(Archive ar, uint8_t& v);
    void ReadWriteArchiveValue(Archive ar, int16_t& v);
    void ReadWriteArchiveValue(Archive ar, uint16_t& v);
    void ReadWriteArchiveValue(Archive ar, int32_t& v);
    void ReadWriteArchiveValue(Archive ar, uint32_t& v);
    void ReadWriteArchiveValue(Archive ar, int64_t& v);
    void ReadWriteArchiveValue(Archive ar, uint64_t& v);

    void ReadWriteArchiveValue(Archive ar, float& v);
    void ReadWriteArchiveValue(Archive ar, double& v);
    void ReadWriteArchiveValue(Archive ar, std::string& v);
    void ReadWriteArchiveValue(Archive ar, index_string& v);
    void ReadWriteArchiveValue(Archive ar, guid_t& v);
    void ReadWriteArchiveValue(Archive ar, ArchiveBlobHandle& v);

    template<typename T>
    void ReadWriteArchiveValue(Archive ar, std::vector<T>& v)
    {
        size_t count = v.size();
        if (!ar.Array(count)) return;

        if (ar.IsReading())
        {
            std::vector<T> parsed(count);
            for (size_t i = 0; i < count; ++i)
            {
                ReadWriteArchiveValue(ar.Element(i), parsed[i]);
            }
            v = std::move(parsed);
        }
        else
        {
            for (size_t i = 0; i < count; ++i)
                ReadWriteArchiveValue(ar.Element(i), v[i]);
        }
    }

    template<typename T> requires std::is_enum_v<T>
    void ReadWriteArchiveValue(Archive ar, T& v)
    {
        using BoxingT = get_boxing_type_t<T>;
        if (ar.IsWriting())
        {
            ar.Write(BoxingT::StaticFindName(v));
            return;
        }

        if (ar.Type() == ArchiveValueType::String)
        {
            std::string text;
            uint32_t number = 0;
            if (ar.TryRead(text) && Enum::StaticTryParse(cltypeof<BoxingT>(), text, &number))
                v = static_cast<T>(number);
        }
        else if (ar.Type() == ArchiveValueType::Int)
        {
            int64_t number = 0;
            if (ar.TryRead(number)) v = static_cast<T>(number);
        }
        else if (ar.Type() == ArchiveValueType::Unsigned)
        {
            uint64_t number = 0;
            if (ar.TryRead(number)) v = static_cast<T>(number);
        }
    }
}

namespace jxcorlib
{
    void ReadWriteArchiveValue(ser::Archive ar, TypeHandle& v);
}
