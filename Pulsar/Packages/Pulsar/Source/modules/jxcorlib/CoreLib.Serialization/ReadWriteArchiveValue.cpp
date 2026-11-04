#include "ReadWriteArchiveValue.h"
#include "JsonSerializer.h"
#include <CoreLib/Reflection.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace jxcorlib::ser
{
    namespace
    {
        template<typename T>
        bool TryReadNumber(Archive ar, T& value)
        {
            if constexpr (std::is_floating_point_v<T>)
            {
                double number = 0;
                if (!ar.TryRead(number) || !std::isfinite(number) ||
                    number < -static_cast<double>(std::numeric_limits<T>::max()) ||
                    number > static_cast<double>(std::numeric_limits<T>::max()))
                    return false;
                value = static_cast<T>(number);
            }
            else if constexpr (std::is_signed_v<T>)
            {
                int64_t number = 0;
                if (!ar.TryRead(number) || !std::in_range<T>(number)) return false;
                value = static_cast<T>(number);
            }
            else
            {
                uint64_t number = 0;
                if (!ar.TryRead(number) || !std::in_range<T>(number)) return false;
                value = static_cast<T>(number);
            }
            return true;
        }

        template<typename T>
        void ReadWriteIntegral(Archive ar, T& v)
        {
            if constexpr (std::is_signed_v<T>)
            {
                if (ar.IsWriting())
                {
                    ar.Write(static_cast<int64_t>(v));
                    return;
                }
                TryReadNumber(ar, v);
            }
            else
            {
                if (ar.IsWriting())
                {
                    ar.Write(static_cast<uint64_t>(v));
                    return;
                }
                TryReadNumber(ar, v);
            }
        }

        void WritePrimitive(Archive ar, const SPtr<Object>& value)
        {
            Type* type = value->GetType();
            if (type == cltypeof<Boolean>())         { ar.Write(UnboxUtil::Unbox<bool>(value)); }
            else if (type == cltypeof<Integer32>())  { ar.Write(static_cast<int64_t>(UnboxUtil::Unbox<int32_t>(value))); }
            else if (type == cltypeof<UInteger32>()) { ar.Write(static_cast<uint64_t>(UnboxUtil::Unbox<uint32_t>(value))); }
            else if (type == cltypeof<Integer64>())  { ar.Write(UnboxUtil::Unbox<int64_t>(value)); }
            else if (type == cltypeof<UInteger64>()) { ar.Write(UnboxUtil::Unbox<uint64_t>(value)); }
            else if (type == cltypeof<Integer16>())  { ar.Write(static_cast<int64_t>(UnboxUtil::Unbox<int16_t>(value))); }
            else if (type == cltypeof<UInteger16>()) { ar.Write(static_cast<uint64_t>(UnboxUtil::Unbox<uint16_t>(value))); }
            else if (type == cltypeof<Integer8>())   { ar.Write(static_cast<int64_t>(UnboxUtil::Unbox<int8_t>(value))); }
            else if (type == cltypeof<UInteger8>())  { ar.Write(static_cast<uint64_t>(UnboxUtil::Unbox<uint8_t>(value))); }
            else if (type == cltypeof<Single32>())   { ar.Write(static_cast<double>(UnboxUtil::Unbox<float>(value))); }
            else if (type == cltypeof<Double64>())   { ar.Write(UnboxUtil::Unbox<double>(value)); }
            else if (type == cltypeof<String>())     { ar.Write(UnboxUtil::Unbox<string>(value)); }
        }

        template<typename T>
        bool ReadPrimitiveValue(Archive ar, SPtr<Object>& value)
        {
            T v = value ? UnboxUtil::Unbox<T>(value) : T{};
            if constexpr ((std::is_integral_v<T> && !std::is_same_v<T, bool>) || std::is_floating_point_v<T>)
            {
                if (!TryReadNumber(ar, v)) return false;
            }
            else
            {
                if (!ar.TryRead(v)) return false;
            }
            value = mkbox(v);
            return true;
        }

        bool ReadPrimitive(Archive ar, Type* type, SPtr<Object>& value)
        {
            if (type == cltypeof<Boolean>())         return ReadPrimitiveValue<bool>(ar, value);
            if (type == cltypeof<Integer32>())       return ReadPrimitiveValue<int32_t>(ar, value);
            if (type == cltypeof<UInteger32>())      return ReadPrimitiveValue<uint32_t>(ar, value);
            if (type == cltypeof<Integer64>())       return ReadPrimitiveValue<int64_t>(ar, value);
            if (type == cltypeof<UInteger64>())      return ReadPrimitiveValue<uint64_t>(ar, value);
            if (type == cltypeof<Integer16>())       return ReadPrimitiveValue<int16_t>(ar, value);
            if (type == cltypeof<UInteger16>())      return ReadPrimitiveValue<uint16_t>(ar, value);
            if (type == cltypeof<Integer8>())        return ReadPrimitiveValue<int8_t>(ar, value);
            if (type == cltypeof<UInteger8>())       return ReadPrimitiveValue<uint8_t>(ar, value);
            if (type == cltypeof<Single32>())        return ReadPrimitiveValue<float>(ar, value);
            if (type == cltypeof<Double64>())        return ReadPrimitiveValue<double>(ar, value);
            if (type == cltypeof<String>())          return ReadPrimitiveValue<std::string>(ar, value);
            return false;
        }

        bool SerializeDynamicValue(Archive ar, SPtr<Object>& value, Type* fieldType);

        void SerializeObjectFields(Archive ar, Object* obj)
        {
            array_list<FieldInfo*> fields;
            obj->GetType()->GetFieldInfos(fields, TypeBinding::NonPublic);
            for (FieldInfo* field : fields)
            {
                if (field->IsDefinedAttribute(cltypeof<NoSerializableAttribtue>()))
                    continue;

                auto fieldValue = field->GetValue(obj);
                if (ar.IsReading())
                {
                    auto fieldArchive = ar.Field(field->GetName());
                    if (fieldArchive.IsValid() && ReadWriteArchiveValue(fieldArchive, fieldValue, field->GetFieldType()))
                        field->SetValue(obj, fieldValue);
                }
                else
                {
                    ArchiveField(ar, field->GetName(), fieldValue, field->GetFieldType());
                }
            }
        }

        bool SerializeDynamicValue(Archive ar, SPtr<Object>& value, Type* fieldType)
        {
            if (!ar.IsValid()) return false;

            if (ar.IsWriting())
            {
                if (!value)
                {
                    ar.WriteNull();
                    return true;
                }

                Type* type = value->GetType();
                if (type->IsPrimitiveType())
                {
                    WritePrimitive(ar, value);
                    return true;
                }

                if (type->IsEnum())
                {
                    ar.Write(static_cast<Enum*>(value.get())->GetName());
                    return true;
                }

                if (auto stringify = interface_cast<IStringify>(value.get()))
                {
                    ar.Write(stringify->IStringify_Stringify());
                    return true;
                }

                if (auto list = interface_cast<IList>(value.get()))
                {
                    size_t count = static_cast<size_t>(list->GetCount());
                    if (!ar.Array(count)) return false;
                    Type* elementType = list->GetIListElementType();
                    bool accepted = true;
                    for (size_t i = 0; i < count; ++i)
                    {
                        SPtr<Object> element = list->At(static_cast<int32_t>(i));
                        accepted = SerializeDynamicValue(ar.Element(i), element, elementType) && accepted;
                    }
                    return accepted;
                }

                if (!ar.Object()) return false;
                if (fieldType && type != fieldType)
                {
                    auto typeField = ar.Field("$type");
                    typeField.Write(util::GetSerializableTypeName(type));
                }
                SerializeObjectFields(ar, value.get());
                return true;
            }

            // reading: the declared field type drives interpretation, so it is required
            if (!fieldType) return false;

            if (ar.IsNull())
            {
                const bool isPointer = fieldType->IsSubclassOf(cltypeof<PointerBoxingObject>());
                const bool isValue = fieldType->IsPrimitiveType() || fieldType->IsEnum() ||
                    (fieldType->IsImplementedInterface(cltypeof<IStringify>()) && !isPointer);
                if (isValue)
                {
                    if (!value) value = fieldType->CreateSharedInstance({});
                    return false;
                }
                ar.ReadNull();
                value.reset();
                return true;
            }

            if (fieldType->IsPrimitiveType())
                return ReadPrimitive(ar, fieldType, value);

            if (fieldType->IsEnum())
            {
                uint32_t enumValue = 0;
                if (ar.Type() == ArchiveValueType::String)
                {
                    std::string text;
                    if (!ar.TryRead(text)) return false;
                    if (!Enum::StaticTryParse(fieldType, text, &enumValue))
                        return false;
                }
                else if (ar.Type() == ArchiveValueType::Int)
                {
                    int64_t number = 0;
                    if (!ar.TryRead(number)) return false;
                    enumValue = static_cast<uint32_t>(number);
                }
                else if (ar.Type() == ArchiveValueType::Unsigned)
                {
                    uint64_t number = 0;
                    if (!ar.TryRead(number)) return false;
                    enumValue = static_cast<uint32_t>(number);
                }
                else
                {
                    return false;
                }

                auto enumObject = sptr_cast<Enum>(fieldType->CreateSharedInstance({}));
                enumObject->SetValue(enumValue);
                value = std::move(enumObject);
                return true;
            }

            if (fieldType->IsImplementedInterface(cltypeof<IStringify>()))
            {
                std::string text;
                if (!ar.TryRead(text)) return false;

                auto parsed = fieldType->CreateSharedInstance({});
                interface_cast<IStringify>(parsed.get())->IStringify_Parse(text);
                value = std::move(parsed);
                return true;
            }

            if (fieldType->IsImplementedInterface(cltypeof<IList>()))
            {
                size_t count = 0;
                if (!ar.Array(count)) return false;

                auto parsed = fieldType->CreateSharedInstance({});
                auto list = interface_cast<IList>(parsed.get());
                Type* elementType = list->GetIListElementType();
                for (size_t i = 0; i < count; ++i)
                {
                    auto elementArchive = ar.Element(i);
                    SPtr<Object> element;
                    if (!SerializeDynamicValue(elementArchive, element, elementType) && !element)
                        return false;
                    list->Add(element);
                }
                value = std::move(parsed);
                return true;
            }

            if (!ar.Object()) return false;

            Type* type = fieldType;
            const auto names = ar.GetFieldNames();
            if (std::find(names.begin(), names.end(), "$type") != names.end())
            {
                std::string typeName;
                if (!ar.Field("$type").TryRead(typeName)) return false;
                Type* dynamicType = util::GetSerializableType(typeName);
                if (!dynamicType || (fieldType && !dynamicType->IsSubclassOf(fieldType)))
                    return false;
                type = dynamicType;
            }

            if (!value || value->GetType() != type)
                value = type->CreateSharedInstance({});
            SerializeObjectFields(ar, value.get());
            return true;
        }
    }

    void ReadWriteArchiveValue(Archive ar, bool& v)
    {
        if (ar.IsWriting()) ar.Write(v);
        else ar.TryRead(v);
    }

    void ReadWriteArchiveValue(Archive ar, int8_t& v) { ReadWriteIntegral(ar, v); }
    void ReadWriteArchiveValue(Archive ar, uint8_t& v) { ReadWriteIntegral(ar, v); }
    void ReadWriteArchiveValue(Archive ar, int16_t& v) { ReadWriteIntegral(ar, v); }
    void ReadWriteArchiveValue(Archive ar, uint16_t& v) { ReadWriteIntegral(ar, v); }
    void ReadWriteArchiveValue(Archive ar, int32_t& v) { ReadWriteIntegral(ar, v); }
    void ReadWriteArchiveValue(Archive ar, uint32_t& v) { ReadWriteIntegral(ar, v); }
    void ReadWriteArchiveValue(Archive ar, int64_t& v) { ReadWriteIntegral(ar, v); }
    void ReadWriteArchiveValue(Archive ar, uint64_t& v) { ReadWriteIntegral(ar, v); }

    void ReadWriteArchiveValue(Archive ar, float& v)
    {
        if (ar.IsWriting())
        {
            ar.Write(static_cast<double>(v));
            return;
        }
        TryReadNumber(ar, v);
    }

    void ReadWriteArchiveValue(Archive ar, double& v)
    {
        if (ar.IsWriting()) ar.Write(v);
        else ar.TryRead(v);
    }

    void ReadWriteArchiveValue(Archive ar, std::string& v)
    {
        if (ar.IsWriting()) ar.Write(v);
        else ar.TryRead(v);
    }

    void ReadWriteArchiveValue(Archive ar, index_string& v)
    {
        if (ar.IsWriting()) ar.Write(v);
        else ar.TryRead(v);
    }

    void ReadWriteArchiveValue(Archive ar, guid_t& v)
    {
        if (ar.IsWriting())
        {
            ar.Write(v.to_string());
            return;
        }
        std::string text;
        if (!ar.TryRead(text)) return;
        guid_t parsed;
        if (guid_t::try_parse(text, parsed)) v = parsed;
    }

    void ReadWriteArchiveValue(Archive ar, ArchiveBlobHandle& v)
    {
        if (ar.IsReading())
        {
            ArchiveBlobHandle parsed;
            std::string id;
            if (!ar.Object() || !ar.Field("Id").TryRead(id) || !guid_t::try_parse(id, parsed.Id) ||
                !ar.Field("Offset").TryRead(parsed.Offset) || !ar.Field("Size").TryRead(parsed.Size))
            {
                v = {};
                return;
            }
            v = parsed;
            return;
        }
        if (!ar.Object()) return;
        ArchiveField(ar, "Id", v.Id);
        ArchiveField(ar, "Offset", v.Offset);
        ArchiveField(ar, "Size", v.Size);
    }

    void ReadWriteArchiveValue(Archive ar, Object& value)
    {
        if (ar.Object()) SerializeObjectFields(ar, &value);
    }

    bool ReadWriteArchiveValue(Archive ar, SPtr<Object>& value, Type* fieldType)
    {
        return SerializeDynamicValue(ar, value, fieldType);
    }

    bool ArchiveField(Archive ar, std::string_view name, SPtr<Object>& value, Type* fieldType)
    {
        auto field = ar.Field(name);
        if (!field.IsValid()) return false;
        SerializeDynamicValue(field, value, fieldType);
        return true;
    }
}

namespace jxcorlib
{
    void ReadWriteArchiveValue(ser::Archive ar, TypeHandle& v)
    {
        if (ar.IsWriting())
        {
            std::string text;
            if (v.Value) text = v.Value->GetAssemblyQualifiedName();
            ar.Write(text);
            return;
        }
        if (ar.Type() != ser::ArchiveValueType::String) return;

        std::string text;
        if (!ar.TryRead(text)) return;
        if (text.empty())
        {
            v = TypeHandle{};
            return;
        }

        BoxingTypeHandle box;
        box.IStringify_Parse(text);
        TypeHandle parsed = box.get_unboxing_value();
        if (parsed.Value) v = parsed;
    }
}
