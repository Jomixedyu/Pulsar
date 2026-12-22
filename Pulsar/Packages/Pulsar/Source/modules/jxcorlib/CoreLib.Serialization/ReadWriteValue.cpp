#include "ReadWriteValue.h"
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
        bool TryReadNumber(NodeAccessor node, T& value)
        {
            if constexpr (std::is_floating_point_v<T>)
            {
                double number = 0;
                if (!node.TryRead(number) || !std::isfinite(number) ||
                    number < -static_cast<double>(std::numeric_limits<T>::max()) ||
                    number > static_cast<double>(std::numeric_limits<T>::max()))
                    return false;
                value = static_cast<T>(number);
            }
            else if constexpr (std::is_signed_v<T>)
            {
                int64_t number = 0;
                if (!node.TryRead(number) || !std::in_range<T>(number)) return false;
                value = static_cast<T>(number);
            }
            else
            {
                uint64_t number = 0;
                if (!node.TryRead(number) || !std::in_range<T>(number)) return false;
                value = static_cast<T>(number);
            }
            return true;
        }

        template<typename T>
        void ReadWriteIntegral(NodeAccessor node, T& v)
        {
            if constexpr (std::is_signed_v<T>)
            {
                if (node.IsWriting())
                {
                    node.Write(static_cast<int64_t>(v));
                    return;
                }
                TryReadNumber(node, v);
            }
            else
            {
                if (node.IsWriting())
                {
                    node.Write(static_cast<uint64_t>(v));
                    return;
                }
                TryReadNumber(node, v);
            }
        }

        void WritePrimitive(NodeAccessor node, const SPtr<Object>& value)
        {
            Type* type = value->GetType();
            if (type == cltypeof<Boolean>())         { node.Write(UnboxUtil::Unbox<bool>(value)); }
            else if (type == cltypeof<Integer32>())  { node.Write(static_cast<int64_t>(UnboxUtil::Unbox<int32_t>(value))); }
            else if (type == cltypeof<UInteger32>()) { node.Write(static_cast<uint64_t>(UnboxUtil::Unbox<uint32_t>(value))); }
            else if (type == cltypeof<Integer64>())  { node.Write(UnboxUtil::Unbox<int64_t>(value)); }
            else if (type == cltypeof<UInteger64>()) { node.Write(UnboxUtil::Unbox<uint64_t>(value)); }
            else if (type == cltypeof<Integer16>())  { node.Write(static_cast<int64_t>(UnboxUtil::Unbox<int16_t>(value))); }
            else if (type == cltypeof<UInteger16>()) { node.Write(static_cast<uint64_t>(UnboxUtil::Unbox<uint16_t>(value))); }
            else if (type == cltypeof<Integer8>())   { node.Write(static_cast<int64_t>(UnboxUtil::Unbox<int8_t>(value))); }
            else if (type == cltypeof<UInteger8>())  { node.Write(static_cast<uint64_t>(UnboxUtil::Unbox<uint8_t>(value))); }
            else if (type == cltypeof<Single32>())   { node.Write(static_cast<double>(UnboxUtil::Unbox<float>(value))); }
            else if (type == cltypeof<Double64>())   { node.Write(UnboxUtil::Unbox<double>(value)); }
            else if (type == cltypeof<String>())     { node.Write(UnboxUtil::Unbox<string>(value)); }
        }

        template<typename T>
        bool ReadPrimitiveValue(NodeAccessor node, SPtr<Object>& value)
        {
            T v = value ? UnboxUtil::Unbox<T>(value) : T{};
            if constexpr ((std::is_integral_v<T> && !std::is_same_v<T, bool>) || std::is_floating_point_v<T>)
            {
                if (!TryReadNumber(node, v)) return false;
            }
            else
            {
                if (!node.TryRead(v)) return false;
            }
            value = mkbox(v);
            return true;
        }

        bool ReadPrimitive(NodeAccessor node, Type* type, SPtr<Object>& value)
        {
            if (type == cltypeof<Boolean>())         return ReadPrimitiveValue<bool>(node, value);
            if (type == cltypeof<Integer32>())       return ReadPrimitiveValue<int32_t>(node, value);
            if (type == cltypeof<UInteger32>())      return ReadPrimitiveValue<uint32_t>(node, value);
            if (type == cltypeof<Integer64>())       return ReadPrimitiveValue<int64_t>(node, value);
            if (type == cltypeof<UInteger64>())      return ReadPrimitiveValue<uint64_t>(node, value);
            if (type == cltypeof<Integer16>())       return ReadPrimitiveValue<int16_t>(node, value);
            if (type == cltypeof<UInteger16>())      return ReadPrimitiveValue<uint16_t>(node, value);
            if (type == cltypeof<Integer8>())        return ReadPrimitiveValue<int8_t>(node, value);
            if (type == cltypeof<UInteger8>())       return ReadPrimitiveValue<uint8_t>(node, value);
            if (type == cltypeof<Single32>())        return ReadPrimitiveValue<float>(node, value);
            if (type == cltypeof<Double64>())        return ReadPrimitiveValue<double>(node, value);
            if (type == cltypeof<String>())          return ReadPrimitiveValue<std::string>(node, value);
            return false;
        }

        bool SerializeDynamicValue(NodeAccessor node, SPtr<Object>& value, Type* fieldType);

        void SerializeObjectFields(NodeAccessor node, Object* obj)
        {
            array_list<FieldInfo*> fields;
            obj->GetType()->GetFieldInfos(fields, TypeBinding::NonPublic);
            for (FieldInfo* field : fields)
            {
                if (field->IsDefinedAttribute(cltypeof<NoSerializableAttribtue>()))
                    continue;

                auto fieldValue = field->GetValue(obj);
                if (node.IsReading())
                {
                    auto fieldArchive = node.Field(field->GetName());
                    if (fieldArchive.IsValid() && ReadWriteValue(fieldArchive, fieldValue, field->GetFieldType()))
                        field->SetValue(obj, fieldValue);
                }
                else
                {
                    Field(node, field->GetName(), fieldValue, field->GetFieldType());
                }
            }
        }

        bool SerializeDynamicValue(NodeAccessor node, SPtr<Object>& value, Type* fieldType)
        {
            if (!node.IsValid()) return false;

            if (node.IsWriting())
            {
                if (!value)
                {
                    node.WriteNull();
                    return true;
                }

                Type* type = value->GetType();
                if (type->IsPrimitiveType())
                {
                    WritePrimitive(node, value);
                    return true;
                }

                if (type->IsEnum())
                {
                    node.Write(static_cast<Enum*>(value.get())->GetName());
                    return true;
                }

                if (auto* references = node.GetReferences())
                {
                    if (auto* pointer = dynamic_cast<PointerBoxingObject*>(value.get()))
                    {
                        references->WriteReference(node, pointer->GetPointer());
                        return !node.HasError();
                    }
                }

                if (auto stringify = interface_cast<IStringify>(value.get()))
                {
                    auto text = stringify->IStringify_Stringify();
                    if (dynamic_cast<PointerBoxingObject*>(value.get()) && text.empty()) node.WriteNull();
                    else node.Write(text);
                    return true;
                }

                if (auto list = interface_cast<IList>(value.get()))
                {
                    size_t count = static_cast<size_t>(list->GetCount());
                    if (!node.PrepareArray(count)) return false;
                    Type* elementType = list->GetIListElementType();
                    bool accepted = true;
                    for (size_t i = 0; i < count; ++i)
                    {
                        SPtr<Object> element = list->At(static_cast<int32_t>(i));
                        accepted = SerializeDynamicValue(node.Element(i), element, elementType) && accepted;
                    }
                    return accepted;
                }

                if (!node.PrepareObject()) return false;
                if (fieldType && type != fieldType)
                {
                    auto typeField = node.Field("$type");
                    typeField.Write(util::GetSerializableTypeName(type));
                }
                SerializeObjectFields(node, value.get());
                return true;
            }

            // reading: the declared field type drives interpretation, so it is required
            if (!fieldType) return false;

            if (node.IsNull())
            {
                const bool isPointer = fieldType->IsSubclassOf(cltypeof<PointerBoxingObject>());
                const bool isValue = fieldType->IsPrimitiveType() || fieldType->IsEnum() ||
                    (fieldType->IsImplementedInterface(cltypeof<IStringify>()) && !isPointer);
                if (isValue)
                {
                    if (!value) value = fieldType->CreateSharedInstance({});
                    return false;
                }
                node.ReadNull();
                if (isPointer) value = fieldType->CreateSharedInstance({});
                else value.reset();
                return true;
            }

            if (fieldType->IsPrimitiveType())
                return ReadPrimitive(node, fieldType, value);

            if (fieldType->IsEnum())
            {
                uint32_t enumValue = 0;
                if (node.Type() == ValueType::String)
                {
                    std::string text;
                    if (!node.TryRead(text)) return false;
                    if (!Enum::StaticTryParse(fieldType, text, &enumValue))
                        return false;
                }
                else if (node.Type() == ValueType::Int)
                {
                    int64_t number = 0;
                    if (!node.TryRead(number)) return false;
                    enumValue = static_cast<uint32_t>(number);
                }
                else if (node.Type() == ValueType::Unsigned)
                {
                    uint64_t number = 0;
                    if (!node.TryRead(number)) return false;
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

            if (node.GetReferences() && fieldType->IsSubclassOf(cltypeof<PointerBoxingObject>()))
            {
                auto parsed = fieldType->CreateSharedInstance({});
                auto* pointer = dynamic_cast<PointerBoxingObject*>(parsed.get());
                if (!pointer) { node.Fail(); return false; }
                pointer->SetPointer(node.GetReferences()->ReadReference(node));
                if (node.HasError()) return false;
                value = std::move(parsed);
                return true;
            }

            if (fieldType->IsImplementedInterface(cltypeof<IStringify>()))
            {
                std::string text;
                if (!node.TryRead(text)) return false;

                auto parsed = fieldType->CreateSharedInstance({});
                interface_cast<IStringify>(parsed.get())->IStringify_Parse(text);
                value = std::move(parsed);
                return true;
            }

            if (fieldType->IsImplementedInterface(cltypeof<IList>()))
            {
                size_t count = 0;
                if (!node.PrepareArray(count)) return false;

                auto parsed = fieldType->CreateSharedInstance({});
                auto list = interface_cast<IList>(parsed.get());
                Type* elementType = list->GetIListElementType();
                for (size_t i = 0; i < count; ++i)
                {
                    auto elementArchive = node.Element(i);
                    SPtr<Object> element;
                    if (!SerializeDynamicValue(elementArchive, element, elementType) && !element)
                        return false;
                    list->Add(element);
                }
                value = std::move(parsed);
                return true;
            }

            if (!node.PrepareObject()) return false;

            Type* type = fieldType;
            const auto names = node.GetFieldNames();
            if (std::find(names.begin(), names.end(), "$type") != names.end())
            {
                std::string typeName;
                if (!node.Field("$type").TryRead(typeName)) return false;
                Type* dynamicType = util::GetSerializableType(typeName);
                if (!dynamicType || (fieldType && !dynamicType->IsSubclassOf(fieldType)))
                    return false;
                type = dynamicType;
            }

            if (!value || value->GetType() != type)
                value = type->CreateSharedInstance({});
            SerializeObjectFields(node, value.get());
            return true;
        }
    }

    void ReadWriteValue(NodeAccessor node, bool& v)
    {
        if (node.IsWriting()) node.Write(v);
        else node.TryRead(v);
    }

    void ReadWriteValue(NodeAccessor node, int8_t& v) { ReadWriteIntegral(node, v); }
    void ReadWriteValue(NodeAccessor node, uint8_t& v) { ReadWriteIntegral(node, v); }
    void ReadWriteValue(NodeAccessor node, int16_t& v) { ReadWriteIntegral(node, v); }
    void ReadWriteValue(NodeAccessor node, uint16_t& v) { ReadWriteIntegral(node, v); }
    void ReadWriteValue(NodeAccessor node, int32_t& v) { ReadWriteIntegral(node, v); }
    void ReadWriteValue(NodeAccessor node, uint32_t& v) { ReadWriteIntegral(node, v); }
    void ReadWriteValue(NodeAccessor node, int64_t& v) { ReadWriteIntegral(node, v); }
    void ReadWriteValue(NodeAccessor node, uint64_t& v) { ReadWriteIntegral(node, v); }

    void ReadWriteValue(NodeAccessor node, float& v)
    {
        if (node.IsWriting())
        {
            node.Write(static_cast<double>(v));
            return;
        }
        TryReadNumber(node, v);
    }

    void ReadWriteValue(NodeAccessor node, double& v)
    {
        if (node.IsWriting()) node.Write(v);
        else node.TryRead(v);
    }

    void ReadWriteValue(NodeAccessor node, std::string& v)
    {
        if (node.IsWriting()) node.Write(v);
        else node.TryRead(v);
    }

    void ReadWriteValue(NodeAccessor node, index_string& v)
    {
        if (node.IsWriting()) node.Write(v);
        else node.TryRead(v);
    }

    void ReadWriteValue(NodeAccessor node, guid_t& v)
    {
        if (node.IsWriting())
        {
            node.Write(v.to_string());
            return;
        }
        std::string text;
        if (!node.TryRead(text)) return;
        guid_t parsed;
        if (guid_t::try_parse(text, parsed)) v = parsed;
    }

    void ReadWriteValue(NodeAccessor node, Object& value)
    {
        if (node.PrepareObject()) SerializeObjectFields(node, &value);
    }

    bool ReadWriteValue(NodeAccessor node, SPtr<Object>& value, Type* fieldType)
    {
        return SerializeDynamicValue(node, value, fieldType);
    }

    bool Field(NodeAccessor node, std::string_view name, SPtr<Object>& value, Type* fieldType)
    {
        auto field = node.Field(name);
        if (!field.IsValid()) return false;
        SerializeDynamicValue(field, value, fieldType);
        return true;
    }
}

namespace jxcorlib
{
    void ReadWriteValue(ser::NodeAccessor node, TypeHandle& v)
    {
        if (node.IsWriting())
        {
            std::string text;
            if (v.Value) text = v.Value->GetAssemblyQualifiedName();
            node.Write(text);
            return;
        }
        if (node.Type() != ser::ValueType::String) return;

        std::string text;
        if (!node.TryRead(text)) return;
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
