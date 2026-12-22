#include "Assets/TextureCube.h"

#include "Application.h"
#include <Pulsar/Rendering/RenderThread.h>
#include <Pulsar/Rendering/TextureProxy.h>

#include <ranges>

namespace pulsar
{
    static void GeneratePlaneX(array_list<StaticMeshVertex>& arr, float _x, float _y, float _z, float dir)
    {
        float x = _x * dir;
        float y = _y;
        float z = _z * dir;
        float n = dir;
        arr.push_back({{x, y, -z}, {n, 0, 0}});
        arr.push_back({{x, -y, -z}, {n, 0, 0}});
        arr.push_back({{x, y, z}, {n, 0, 0}});
        arr.push_back({{x, y, z}, {n, 0, 0}});
        arr.push_back({{x, -y, -z}, {n, 0, 0}});
        arr.push_back({{x, -y, z}, {n, 0, 0}});
    }
    static void GeneratePlaneY(array_list<StaticMeshVertex>& arr, float _x, float _y, float _z, float dir)
    {
        float x = _x;
        float y = _y * dir;
        float z = _z * dir;
        float n = dir;
        arr.push_back({{-x, y, z}, {0, n, 0}});
        arr.push_back({{-x, y, -z}, {0, n, 0}});
        arr.push_back({{x, y, z}, {0, n, 0}});
        arr.push_back({{x, y, z}, {0, n, 0}});
        arr.push_back({{-x, y, -z}, {0, n, 0}});
        arr.push_back({{x, y, -z}, {0, n, 0}});
    }
    static void GeneratePlaneZ(array_list<StaticMeshVertex>& arr, float _x, float _y, float _z, float dir)
    {
        float x = _x * dir;
        float y = _y;
        float z = _z * dir;
        float n = dir;
        arr.push_back({{x, y, z}, {0, 0, n}});
        arr.push_back({{x, -y, z}, {0, 0, n}});
        arr.push_back({{-x, y, z}, {0, 0, n}});
        arr.push_back({{-x, y, z}, {0, 0, n}});
        arr.push_back({{x, -y, z}, {0, 0, n}});
        arr.push_back({{-x, -y, z}, {0, 0, n}});
    }

    static array_list<StaticMeshVertex> GenerateCube(float x, float y, float z)
    {
        array_list<StaticMeshVertex> vert;
        vert.reserve(36);
        constexpr float extent = 1;
        GeneratePlaneX(vert, extent, extent, extent, 1);
        GeneratePlaneX(vert, extent, extent, extent, -1);
        GeneratePlaneY(vert, extent, extent, extent, 1);
        GeneratePlaneY(vert, extent, extent, extent, -1);
        GeneratePlaneZ(vert, extent, extent, extent, 1);
        GeneratePlaneZ(vert, extent, extent, extent, -1);
        return vert;
    }

    bool TextureCube::UpdateRenderResource()
    {
        if (m_isCreatedGPUResource)
        {
            return true;
        }

        auto* renderThread = Application::GetRenderThread();
        if (!renderThread || m_width <= 0) return false;

        gfx::GFXSamplerConfig sampler{};
        sampler.Filter = GetSamplerFilter();
        sampler.AddressMode = GetSamplerAddressMode();

        m_proxy = std::make_shared<rendering::TextureProxy>();

        auto proxy = m_proxy;
        const int32_t size = m_width;
        renderThread->EnqueueUpdate_AnyThread(
            [proxy = std::move(proxy), size, sampler](gfx::GFXResourceRegistry*)
            {
                proxy->InitCube(size, sampler);
            });

        m_isCreatedGPUResource = true;

        return true;
    }
    void TextureCube::ReleaseRenderResource()
    {
        if (!m_isCreatedGPUResource)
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
        m_isCreatedGPUResource = false;
    }

    gfx::GFXTexturePtr TextureCube::GetGfxTexture() const
    {
        return m_proxy ? m_proxy->GetTexture() : nullptr;
    }
} // namespace pulsar
