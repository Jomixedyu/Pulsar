#pragma once

#include <Pulsar/Asset.h>

namespace pulsar
{
    class TextAsset : public ObjectBase
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::TextAsset, ObjectBase);
        friend class TextAssetImporter;
    public:
        static RCPtr<TextAsset> StaticCreate(string_view str);
        static RCPtr<TextAsset> StaticCreate(string&& str);
    public:
        const string& get_text() const { return this->text_; }

    private:
        string text_;
    };
    DECL_PTR(TextAsset);

}
