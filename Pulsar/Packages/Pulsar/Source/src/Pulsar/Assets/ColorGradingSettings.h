#pragma once
#include "VolumeSettings.h"
#include <Pulsar/Assets/Texture2D.h>
#include <gfx/GFXTexture.h>

namespace pulsar
{
    CORELIB_DEF_ENUM(AssemblyObject_pulsar, pulsar, LUTColorSpace, Linear, LogC, sRGB);
}

CORELIB_DECL_BOXING(pulsar::LUTColorSpace, pulsar::BoxingLUTColorSpace);

namespace pulsar
{
    class ColorGradingSettings;
    class ColorGradingRenderSnapshot;

    class ColorGradingSettings : public VolumeSettings
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::ColorGradingSettings, VolumeSettings);
    public:
        CORELIB_REFL_DECL_FIELD(m_enabled);
        bool m_enabled = true;

        CORELIB_REFL_DECL_FIELD(m_intensity);
        float m_intensity = 1.0f;

        CORELIB_REFL_DECL_FIELD(m_lutSize);
        int m_lutSize = 16;

        CORELIB_REFL_DECL_FIELD(m_colorSpace);
        LUTColorSpace m_colorSpace = LUTColorSpace::Linear;

        CORELIB_REFL_DECL_FIELD(m_lutTexture);
        ObjectPtr<Texture2D> m_lutTexture;

        bool IsEnabled() const override { return m_enabled; }
        void Blend(float weight, VolumeSettings* accumulator) override;
        void CollectObjectReferences(array_list<ObjectHandle>& references) const override;
        SPtr<VolumeRenderSnapshot> BuildRenderSnapshot() const override;

    private:
        float m_blendWeight       = 0.0f; // transient
        float m_intensitySum      = 0.0f; // transient
        float m_dominantLUTWeight = 0.0f; // transient
    };

    class ColorGradingRenderSnapshot final : public VolumeRenderSnapshot
    {
    public:
        using SettingsType = ColorGradingSettings;
        bool Enabled = false;
        float Intensity = 1.0f;
        int LutSize = 16;
        LUTColorSpace ColorSpace = LUTColorSpace::Linear;
        std::shared_ptr<rendering::TextureProxy> LutTexture;

        Type* GetSettingsType() const override { return cltypeof<ColorGradingSettings>(); }
    };

} // namespace pulsar
