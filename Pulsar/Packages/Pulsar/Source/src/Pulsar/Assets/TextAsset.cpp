#include "Assets/TextAsset.h"
namespace pulsar
{

    ObjectPtr<TextAsset> TextAsset::StaticCreate(string_view str)
    {
        auto self = NewAssetObject<TextAsset>();
        self->text_ = str;
        return self;
    }

    ObjectPtr<TextAsset> TextAsset::StaticCreate(string&& str)
    {
        auto self = NewAssetObject<TextAsset>();
        self->text_ = std::move(str);
        return self;
    }


}
