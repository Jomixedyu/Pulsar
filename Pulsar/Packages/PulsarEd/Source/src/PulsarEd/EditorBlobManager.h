#pragma once
#include <CoreLib.Serialization/BlobManager.h>

namespace pulsared
{
    class EditorBlobManager final : public jxcorlib::ser::BlobManager
    {
    public:
        class AssetScope final
        {
        public:
            explicit AssetScope(jxcorlib::guid_t assetId);
            ~AssetScope();

        private:
            jxcorlib::guid_t m_previous;
        };

        bool Read(const jxcorlib::ser::ArchiveBlobHandle& handle, std::vector<uint8_t>& outData) override;
        bool Write(const void* data, size_t size, jxcorlib::ser::ArchiveBlobHandle& outHandle) override;
    };
}
