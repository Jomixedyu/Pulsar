#include "BlobManager.h"

#include <cassert>

namespace jxcorlib::ser
{
    MemoryBlobManager::MemoryBlobManager() : m_id(guid_t::create_new()) {}

    bool MemoryBlobManager::Read(const ArchiveBlobHandle& blob, std::vector<uint8_t>& outData)
    {
        assert(blob.Id == m_id && "Blob belongs to a different memory manager");
        if (blob.Id != m_id) return false;
        if (blob.Offset > m_data.size() || blob.Size > m_data.size() - static_cast<size_t>(blob.Offset))
            return false;
        const auto begin = m_data.begin() + static_cast<size_t>(blob.Offset);
        outData.assign(begin, begin + static_cast<size_t>(blob.Size));
        return true;
    }

    bool MemoryBlobManager::Write(const void* data, size_t size, ArchiveBlobHandle& outBlob)
    {
        if (size > 0 && !data) return false;
        const size_t offset = m_data.size();
        const auto* bytes = static_cast<const uint8_t*>(data);
        if (size > 0) m_data.insert(m_data.end(), bytes, bytes + size);
        outBlob = { m_id, offset, size };
        return true;
    }
}
