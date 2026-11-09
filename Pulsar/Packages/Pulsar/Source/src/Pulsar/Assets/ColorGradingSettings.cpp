#include "Pulsar/Assets/ColorGradingSettings.h"

namespace pulsar
{
    void ColorGradingSettings::Blend(float weight, VolumeSettings* accumulator)
    {
        auto* acc = static_cast<ColorGradingSettings*>(accumulator);
        if (!m_enabled || weight <= 0.0f)
            return;

        acc->m_enabled = true;
        acc->m_blendWeight += weight;
        acc->m_intensitySum += m_intensity * weight;
        acc->m_intensity = acc->m_intensitySum / acc->m_blendWeight;

        if (weight > acc->m_dominantLUTWeight)
        {
            acc->m_lutTexture = m_lutTexture;
            acc->m_lutSize = m_lutSize;
            acc->m_colorSpace = m_colorSpace;
            acc->m_dominantLUTWeight = weight;
        }
    }

    void ColorGradingSettings::CollectObjectReferences(array_list<ObjectHandle>& references) const
    {
        if (m_lutTexture)
        {
            references.push_back(m_lutTexture.GetHandle());
        }
    }

    SPtr<VolumeRenderSnapshot> ColorGradingSettings::BuildRenderSnapshot() const
    {
        auto snapshot = mksptr(new ColorGradingRenderSnapshot());
        snapshot->Enabled = m_enabled;
        snapshot->Intensity = m_intensity;
        snapshot->LutSize = m_lutSize;
        snapshot->ColorSpace = m_colorSpace;
        if (m_lutTexture)
        {
            m_lutTexture->EnsureGPUResource();
            snapshot->LutTexture = m_lutTexture->GetTextureProxy();
        }
        return snapshot;
    }
}
