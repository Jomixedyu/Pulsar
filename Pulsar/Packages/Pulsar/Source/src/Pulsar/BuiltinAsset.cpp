#include "BuiltinAsset.h"
#include <unordered_map>
#include "AssetManager.h"

#include "Assets/Shader.h"
#include "Assets/Texture2D.h"
#include "Assets/ViewPipelineSettings.h"


namespace pulsar
{

    static auto& Map()
    {
        static std::unordered_map<const char*, RCPtr<ObjectBase>> map;
        return map;
    }

    static RCPtr<ObjectBase> GetOrCreate(const char* name)
    {
        auto& asset = Map()[name];
        if (!asset) asset = AssetManager::Get()->LoadAssetAtPath(name);
        return asset;
    }

    RCPtr<Texture2D> BuiltinAsset::GetTextureBlack()
    {
        return cast<Texture2D>(GetOrCreate(Texture_Black));
    }

    RCPtr<ViewPipelineSettings> BuiltinAsset::GetDefaultViewPipeline()
    {
        return cast<ViewPipelineSettings>(GetOrCreate(ViewPipeline_DefaultScene));
    }

    void BuiltinAsset::ClearAssets()
    {
        Map().clear();
    }

    const char* BuiltinAsset::ResolveTextureDefault(const string& defaultValue)
    {
        if (defaultValue == "T2D_WHITE")  return Texture_White;
        if (defaultValue == "T2D_BLACK")  return Texture_Black;
        if (defaultValue == "T2D_GRAY")   return Texture_Gray;
        if (defaultValue == "T2D_NORMAL_TS") return Texture_DefaultNormal;
        return nullptr;
    }
}
