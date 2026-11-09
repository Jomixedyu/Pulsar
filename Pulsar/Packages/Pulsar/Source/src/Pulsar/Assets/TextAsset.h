#pragma once

#include <Pulsar/AssetObject.h>

namespace pulsar
{
    class TextAsset : public ObjectBase
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::TextAsset, ObjectBase);
        friend class TextAssetImporter;
    public:
        static ObjectPtr<TextAsset> StaticCreate(string_view str);
        static ObjectPtr<TextAsset> StaticCreate(string&& str);
    public:
        const string& get_text() const { return this->text_; }

    private:
        string text_;
    };
    DECL_PTR(TextAsset);

}