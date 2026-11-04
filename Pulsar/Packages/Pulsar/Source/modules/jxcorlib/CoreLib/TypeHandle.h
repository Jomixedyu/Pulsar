#pragma once
#include "Type.h"
#include "BasicTypes.h"
#include "Assembly.h"

namespace jxcorlib
{
    // Serializable type reference: a value wrapping Type*. Serializes through
    // IStringify as the type name, so reflected TypeHandle fields just work.
    struct TypeHandle
    {
        Type* Value = nullptr;

        TypeHandle() = default;
        TypeHandle(std::nullptr_t) {}
        TypeHandle(Type* type) : Value(type) {}

        explicit operator bool() const { return Value != nullptr; }
        bool operator==(const TypeHandle& right) const { return Value == right.Value; }
        bool operator!=(const TypeHandle& right) const { return Value != right.Value; }

        Type* operator->() const { return Value; }
    };

    class BoxingTypeHandle : public BoxingObject, public IStringify
    {
        CORELIB_DEF_TYPE(AssemblyObject_jxcorlib, jxcorlib::BoxingTypeHandle, BoxingObject);
        CORELIB_IMPL_INTERFACES(IStringify)
    public:
        using unboxing_type = TypeHandle;
        TypeHandle get_unboxing_value() const { return value; }

        BoxingTypeHandle() : CORELIB_INIT_INTERFACE(IStringify) {}
        BoxingTypeHandle(TypeHandle v) : CORELIB_INIT_INTERFACE(IStringify), value(v) {}

        virtual void IStringify_Parse(const string& value) override;
        virtual string IStringify_Stringify() override;

        TypeHandle value;
    };
    CORELIB_DECL_SHORTSPTR(BoxingTypeHandle);
}
CORELIB_DECL_BOXING(jxcorlib::TypeHandle, jxcorlib::BoxingTypeHandle);