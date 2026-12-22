#include <CoreLib/File.h>
#include <CoreLib.Serialization/ReadWriteValue.h>
#include <Pulsar/Application.h>
#include <Pulsar/Assets/Texture2D.h>
#include <Pulsar/Util/TextureCompressionUtil.h>
#include <Pulsar/Rendering/RenderThread.h>
#include <Pulsar/Rendering/TextureProxy.h>
#include <gfx/GFXImage.h>
#include <Pulsar/Logger.h>
#include <stdexcept>

namespace pulsar
{
    Texture2D::Texture2D()
        : m_proxy(std::make_shared<rendering::TextureProxy>())
    {
    }
    Texture2D::~Texture2D() = default;

    template <typename T>
    void AssignEnum(T& e, const string& name)
    {
        uint32_t value{};
        Enum::StaticTryParse(cltypeof<get_boxing_type_t<T>>(), name, &value);
        e = (T)value;
    }

    void Texture2D::Serialize(SerializeContext& context)
    {
        auto node = context.Node;

        const bool originMemoryAccepted = context.BulkField(NAMEOF(m_originMemory), m_originMemory);

        ser::Field(node, "IsCompressedNativeData", m_compressedOriginImage);
        ser::Field(node, "Size", m_textureSize);
        ser::Field(node, "ChannelCount", m_channelCount);
        ser::Field(node, "CompressedFormat", m_compressionFormat);
        ser::Field(node, "SamplerFilter", m_samplerFilter);
        ser::Field(node, "SamplerAddressMode", m_samplerAddressMode);

        if (node.IsReading() && originMemoryAccepted)
        {
            m_gpuResourceDirty = !node.HasError();
            m_samplerDirty = !node.HasError();
        }
    }


    void Texture2D::FromNativeData(const uint8_t* data, size_t length, bool compressed, int width, int height, int channel)
    {
        std::vector<uint8_t> bytes(length);
        if (length) std::memcpy(bytes.data(), data, length);
        if (!m_originMemory)
        {
            m_originMemory = BulkDataManager::Create(std::move(bytes));
            base::PostEditChange(nullptr);
        }
        else m_originMemory->Replace(std::move(bytes));
        m_compressedOriginImage = compressed;
        m_textureSize.x = width;
        m_textureSize.y = height;
        m_channelCount = channel;
        m_gpuResourceDirty = true;
        UpdateRenderResource();
    }
    void Texture2D::SetCompressedFormat(TextureCompressionFormat value)
    {
        if (m_compressionFormat == value) return;
        m_compressionFormat = value;
        m_gpuResourceDirty = true;
        if (m_originMemory) UpdateRenderResource();
    }

    void Texture2D::PostEditChange(FieldInfo* info)
    {
        base::PostEditChange(info);
        if (!info) return;
        auto name = info->GetName();
        if (name == NAMEOF(m_compressionFormat))
            m_gpuResourceDirty = true;
        else if (name == NAMEOF(m_samplerFilter) || name == NAMEOF(m_samplerAddressMode))
            m_samplerDirty = true;
        else
            return;

        if (UpdateRenderResource()) SendOuterDependencyMsg(DependencyObjectState::Modified);
    }

    static gfx::GFXTextureFormat _GetTextureFormat(TextureCompressionFormat format)
    {
        return Texture2D::StaticGetFormatMapping(OSPlatform::Windows64)->at(format);
    }

    bool Texture2D::UpdateRenderResource()
    {
        if (m_originMemory && m_originMemory->GetRevision() != m_uploadedRevision) m_gpuResourceDirty = true;
        if (IsRenderResourceCreated() && !m_gpuResourceDirty && !m_samplerDirty) return true;
        auto* renderThread = Application::GetRenderThread();
        if (!renderThread) return false;

        SamplerConfig samplerConfig;
        samplerConfig.Filter = GetSamplerFilter();
        samplerConfig.AddressMode = GetSamplerAddressMode();

        if (IsRenderResourceCreated() && !m_gpuResourceDirty)
        {
            auto proxy = m_proxy;
            renderThread->EnqueueUpdate_AnyThread(
                [proxy = std::move(proxy), samplerConfig](gfx::GFXResourceRegistry*)
                {
                    proxy->UpdateSampler(samplerConfig);
                });
            m_samplerDirty = false;
            return true;
        }

        if (!m_originMemory || m_originMemory->GetSize() == 0 ||
            m_textureSize.x <= 0 || m_textureSize.y <= 0 || m_channelCount < 1 || m_channelCount > 4) return false;

        try
        {
            const auto targetGfxFormat = _GetTextureFormat(m_compressionFormat);
            std::vector<uint8_t> data;
            size_t rawSize = 0;
#ifdef WITH_EDITOR
            std::vector<uint8_t> uncompressedData;
            {
                auto origin = m_originMemory->Read();
                if (m_compressedOriginImage)
                {
                    uncompressedData = gfx::LoadImageFromMemory(origin.data(), origin.size(),
                        nullptr, nullptr, nullptr, m_channelCount);
                }
                else
                {
                    uncompressedData.assign(origin.Bytes().begin(), origin.Bytes().end());
                }
            }
            if (uncompressedData.empty()) return false;
            rawSize = uncompressedData.size();
            data = TextureCompressionUtil::Compress(std::move(uncompressedData),
                m_textureSize.x, m_textureSize.y, m_channelCount, targetGfxFormat);
#else
            return false;
#endif
            if (data.empty()) return false;
            const auto nativeSize = data.size();
            if (!m_proxy) m_proxy = std::make_shared<rendering::TextureProxy>();
            auto proxy = m_proxy;
            const auto width = m_textureSize.x;
            const auto height = m_textureSize.y;
            renderThread->EnqueueUpdate_AnyThread(
                [proxy = std::move(proxy), width, height, targetGfxFormat, samplerConfig, data = std::move(data)](gfx::GFXResourceRegistry*) mutable
                {
                    proxy->Init(width, height, targetGfxFormat, samplerConfig, std::move(data));
                });

            m_cachedUncompressedRawSize = rawSize;
            m_cachedNativeSize = nativeSize;
            m_uploadedRevision = m_originMemory->GetRevision();
            m_gpuResourceDirty = false;
            m_samplerDirty = false;
            m_isCreatedGPUResource = true;
            m_originMemory->Unload();
            return true;
        }
        catch (const std::exception& error)
        {
            Logger::Log("Failed to rebuild texture " + GetName() + ": " + error.what(), LogLevel::Error);
            return false;
        }
    }

    gfx::GFXTexturePtr Texture2D::GetGfxTexture() const
    {
        return m_proxy ? m_proxy->GetTexture() : nullptr;
    }

    void Texture2D::ReleaseRenderResource()
    {
        if (!IsRenderResourceCreated())
        {
            return;
        }
        m_isCreatedGPUResource = false;

        if (auto proxy = std::move(m_proxy))
        {
            if (auto* renderThread = Application::GetRenderThread())
                renderThread->EnqueueDestroy_AnyThread(
                    [proxy = std::move(proxy)](gfx::GFXResourceRegistry*)
                    {
                        proxy->Release();
                    });
        }
    }

    bool Texture2D::IsRenderResourceCreated() const
    {
        return m_isCreatedGPUResource;
    }

    bool Texture2D::IsSRGB() const
    {
        auto fmt = StaticGetFormatMapping(OSPlatform::Windows64)->at(m_compressionFormat);
        return fmt == gfx::GFXTextureFormat::BC3_SRGB || fmt == gfx::GFXTextureFormat::BC7_SRGB || fmt == gfx::GFXTextureFormat::R8G8B8A8_SRGB;
    }

} // namespace pulsar
