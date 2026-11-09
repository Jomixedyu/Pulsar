#include "Pulsar/Assets/CurveLinearColorAtlas.h"

#include "Application.h"
#include <Pulsar/Rendering/RenderThread.h>
#include <Pulsar/Rendering/TextureProxy.h>

namespace pulsar
{

    CurveLinearColorAtlas::CurveLinearColorAtlas()
        : m_width(256), m_height(256)
    {
        init_sptr_member(m_colorCurveAssets);
    }

    void CurveLinearColorAtlas::Serialize(ser::Archive& s)
    {
        base::Serialize(s);
        ser::ArchiveField(s, "width", m_width);
        ser::ArchiveField(s, "height", m_height);

        auto curves = s.Field("curves");
        size_t count = s.IsWriting() ? m_colorCurveAssets->size() : 0;
        if (curves.Array(count))
        {
            if (s.IsReading())
                m_colorCurveAssets->clear();

            for (size_t i = 0; i < count; ++i)
            {
                std::string guidStr;
                if (s.IsWriting())
                    guidStr = m_colorCurveAssets->at(i).GetGuid().to_string();

                ser::ReadWriteArchiveValue(curves.Element(i), guidStr);

                if (s.IsReading())
                {
                    WeakAssetPtr<CurveLinearColor> curve = guidStr;
                    m_colorCurveAssets->push_back(curve.Get());
                }
            }
        }

        if (s.IsReading())
        {
            RebuildObserver();
            Generate();
        }
    }

    void CurveLinearColorAtlas::Generate()
    {
        m_bitmap.resize(m_height * m_width);
        auto bitmapDataSize = m_bitmap.size() * sizeof(Color4b);
        memset(m_bitmap.data(), 0, bitmapDataSize);

        auto curveCount = m_colorCurveAssets->size();
        if (curveCount > m_height)
        {
            curveCount = m_height;
        }

        for (int row = 0; row < curveCount; ++row)
        {
            auto curveAsset = m_colorCurveAssets->at(row).GetPtr();
            if (!curveAsset)
                continue;

            for (int column = 0; column < m_width; ++column)
            {
                auto index = m_width * row + column;
                auto t = (float)column / (float)m_width;
                auto color = curveAsset->SampleColor(t);
                m_bitmap[index] = Color4b(uint8_t(color.r * 255), uint8_t(color.g * 255), uint8_t(color.b * 255), uint8_t(color.a * 255));
            }
        }

        if (m_isCreatedGpuResource)
        {
            array_list<Color4b> bitmapCopy = m_bitmap;
            std::vector<uint8_t> data(
                reinterpret_cast<const uint8_t*>(bitmapCopy.data()),
                reinterpret_cast<const uint8_t*>(bitmapCopy.data() + bitmapCopy.size()));

            SamplerConfig cfg;
            cfg.Filter = GetSamplerFilter();
            cfg.AddressMode = GetSamplerAddressMode();

            // Init is re-init safe: rebuild reuses the same proxy object.
            if (!m_proxy)
                m_proxy = std::make_shared<rendering::TextureProxy>();

            auto proxy = m_proxy;
            const int32_t w = m_width, h = m_height;
            Application::GetRenderThread()->EnqueueUpdate_AnyThread(
                [proxy = std::move(proxy), w, h, cfg, data = std::move(data)](gfx::GFXResourceRegistry*) mutable
                {
                    proxy->Init(w, h, gfx::GFXTextureFormat::R8G8B8A8_UNorm, cfg, std::move(data));
                });
        }

        RuntimeObjectManager::NotifyDependencySource(GetObjectHandle(), DependencyObjectState::Modified);
    }

    gfx::GFXTexturePtr CurveLinearColorAtlas::GetGfxTexture() const
    {
        return m_proxy ? m_proxy->GetTexture() : nullptr;
    }

    bool CurveLinearColorAtlas::EnsureGPUResource()
    {
        if (m_isCreatedGpuResource)
        {
            return true;
        }

        m_isCreatedGpuResource = true;
        Generate();
        return true;
    }

    void CurveLinearColorAtlas::DestroyGPUResource()
    {
        if (!m_isCreatedGpuResource)
        {
            return;
        }

        if (auto proxy = std::move(m_proxy))
        {
            Application::GetRenderThread()->EnqueueDestroy_AnyThread(
                [proxy = std::move(proxy)](gfx::GFXResourceRegistry*)
                {
                    proxy->Release();
                });
        }

        m_isCreatedGpuResource = false;
    }

    int32_t CurveLinearColorAtlas::GetWidth() const
    {
        return m_width;
    }

    int32_t CurveLinearColorAtlas::GetHeight() const
    {
        return m_height;
    }

    void CurveLinearColorAtlas::PostEditChange(FieldInfo* info)
    {
        base::PostEditChange(info);
        if (info->GetName() == NAMEOF(m_colorCurveAssets))
        {
            RebuildObserver();
        }
        Generate();
    }

    void CurveLinearColorAtlas::OnNotifyObserver(ObjectHandle inDependency, DependencyObjectState msg)
    {
        base::OnNotifyObserver(inDependency, msg);
        if (msg == DependencyObjectState::Modified)
        {
            Generate();
        }
    }

    void CurveLinearColorAtlas::GetSubscribeObserverHandles(array_list<ObjectHandle>& out)
    {
        base::GetSubscribeObserverHandles(out);
        for (auto& curve : *m_colorCurveAssets)
        {
            out.push_back(curve.GetHandle());
        }
    }

    void CurveLinearColorAtlas::CollectObjectReferences(array_list<ObjectHandle>& references) const
    {
        base::CollectObjectReferences(references);
        if (m_colorCurveAssets)
        {
            for (auto& curve : *m_colorCurveAssets)
            {
                if (curve) references.push_back(curve.GetHandle());
            }
        }
    }

} // namespace pulsar
