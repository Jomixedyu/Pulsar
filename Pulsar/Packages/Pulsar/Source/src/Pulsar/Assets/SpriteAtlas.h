#pragma once
#include "Texture2D.h"

namespace pulsar
{
    class SpriteInfo : public Object
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::SpriteInfo, Object);
    public:
        CORELIB_REFL_DECL_FIELD(m_name);
        string m_name;
        CORELIB_REFL_DECL_FIELD(m_uv0);
        Vector2f m_uv0{};
        CORELIB_REFL_DECL_FIELD(m_uv1);
        Vector2f m_uv1{};
    };

    class SpriteAtlas : public ObjectBase
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::SpriteAtlas, ObjectBase);
        CORELIB_CLASS_ATTR(new CreateAssetAttribute)
    public:
        SpriteAtlas();

        static ObjectPtr<SpriteAtlas> StaticCreate(index_string name, ObjectPtr<Texture2D> tex, Vector2f uv0, Vector2f uv1);

        void PostEditChange(FieldInfo* info) override;

        ObjectPtr<Texture2D> GetTexture() const noexcept { return m_texture; }
        void             SetTexture(ObjectPtr<Texture2D> tex);

    protected:
        CORELIB_REFL_DECL_FIELD(m_sprites);
        List_sp<SPtr<SpriteInfo>> m_sprites;

        CORELIB_REFL_DECL_FIELD(m_texture);
        ObjectPtr<Texture2D> m_texture;
    };
    DECL_PTR(SpriteAtlas);


    class SpriteAtlasReference : public Object
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::SpriteAtlasReference, Object);
    public:
        CORELIB_REFL_DECL_FIELD(m_atlas);
        ObjectPtr<SpriteAtlas> m_atlas;

        CORELIB_REFL_DECL_FIELD(m_name);
        string m_name{};
    };

}
