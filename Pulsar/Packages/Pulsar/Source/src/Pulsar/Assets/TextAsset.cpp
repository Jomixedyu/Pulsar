#include "Assets/TextAsset.h"
namespace pulsar
{

    RCPtr<TextAsset> TextAsset::StaticCreate(string_view str)
    {
        auto self = NewObject<TextAsset>();
        self->text_ = str;
        return self;
    }

    RCPtr<TextAsset> TextAsset::StaticCreate(string&& str)
    {
        auto self = NewObject<TextAsset>();
        self->text_ = std::move(str);
        return self;
    }


}
