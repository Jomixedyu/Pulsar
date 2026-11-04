#include "TypeHandle.h"


namespace jxcorlib
{
    void BoxingTypeHandle::IStringify_Parse(const string& value)
    {
        this->value.Value = nullptr;
        if (value.empty())
            return;

        this->value.Value = AssemblyManager::FindTypeByAssemblyQualifiedName(value);
    }

    string BoxingTypeHandle::IStringify_Stringify()
    {
        if (!value.Value)
            return {};
        return value.Value->GetAssemblyQualifiedName();
    }
}
