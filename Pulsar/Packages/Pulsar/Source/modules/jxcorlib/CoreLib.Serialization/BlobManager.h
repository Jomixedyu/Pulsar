#pragma once
#include "ArchiveValue.h"

namespace jxcorlib::ser
{
    class BlobManager
    {
    public:
        virtual ~BlobManager() = default;
        virtual bool Read(const ArchiveBlobHandle& blob, std::vector<uint8_t>& outData) = 0;
        virtual bool Write(const void* data, size_t size, ArchiveBlobHandle& outBlob) = 0;
    };

    class MemoryBlobManager final : public BlobManager
    {
    public:
        MemoryBlobManager();
        bool Read(const ArchiveBlobHandle& blob, std::vector<uint8_t>& outData) override;
        bool Write(const void* data, size_t size, ArchiveBlobHandle& outBlob) override;

    private:
        BlobId m_id;
        std::vector<uint8_t> m_data;
    };
}
