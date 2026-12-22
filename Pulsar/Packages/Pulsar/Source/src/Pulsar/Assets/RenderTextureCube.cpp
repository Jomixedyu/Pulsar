#include "Pulsar/Assets/RenderTextureCube.h"

#include "Application.h"
#include <Pulsar/Rendering/RenderThread.h>
#include <Pulsar/Rendering/TextureProxy.h>

namespace pulsar
{

    RenderTextureCube::RenderTextureCube()
        : m_width(1024)
    {
    }

    bool RenderTextureCube::UpdateRenderResource()
    {
        if (m_isCreated)
        {
            return true;
        }
        auto* renderThread = Application::GetRenderThread();
        if (!renderThread || m_width <= 0) return false;

        gfx::GFXSamplerConfig sampler{};
        m_proxy = std::make_shared<rendering::TextureProxy>();

        auto proxy = m_proxy;
        const int32_t size = m_width;
        renderThread->EnqueueUpdate_AnyThread(
            [proxy = std::move(proxy), size, sampler](gfx::GFXResourceRegistry*)
            {
                proxy->InitCube(size, sampler);
            });

        m_isCreated = true;
        return true;
    }

    void RenderTextureCube::ReleaseRenderResource()
    {
        if (!m_isCreated)
        {
            return;
        }
        m_isCreated = false;
        if (auto proxy = std::move(m_proxy))
        {
            Application::GetRenderThread()->EnqueueDestroy_AnyThread(
                [proxy = std::move(proxy)](gfx::GFXResourceRegistry*)
                {
                    proxy->Release();
                });
        }
    }

    bool RenderTextureCube::IsRenderResourceCreated() const
    {
        return m_isCreated;
    }
    int32_t RenderTextureCube::GetWidth() const
    {
        return m_width;
    }
    int32_t RenderTextureCube::GetHeight() const
    {
        return m_width;
    }

    gfx::GFXTexturePtr RenderTextureCube::GetGfxTexture() const
    {
        return m_proxy ? m_proxy->GetTexture() : nullptr;
    }
    void RenderTextureCube::PostEditChange(FieldInfo* info)
    {
        base::PostEditChange(info);
        if (info->GetName() == NAMEOF(m_width))
        {
            SetWidth(m_width);
        }
    }
    void RenderTextureCube::SetWidth(int32_t width)
    {
        m_width = width;
        ReleaseRenderResource();
        UpdateRenderResource();
    }
} // namespace pulsar
