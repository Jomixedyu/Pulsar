#include "BulkData.h"
#include "BulkDataManager.h"
#include <fstream>
#include <stdexcept>

namespace pulsar
{
    BulkData::ReadAccess::ReadAccess(std::shared_ptr<BulkData> owner) : m_owner(std::move(owner))
    {
        if (m_owner->m_writing) throw std::logic_error("Bulk data is being modified");
        m_owner->Load();
        ++m_owner->m_readers;
    }

    BulkData::ReadAccess::~ReadAccess()
    {
        if (m_owner) --m_owner->m_readers;
    }

    BulkData::WriteAccess::WriteAccess(std::shared_ptr<BulkData> owner) : m_owner(std::move(owner))
    {
        if (m_owner->m_writing || m_owner->m_readers) throw std::logic_error("Bulk data is in use");
        m_owner->Load();
        m_owner->m_writing = true;
        m_owner->m_modified = true;
    }

    BulkData::WriteAccess::~WriteAccess()
    {
        if (!m_owner) return;
        m_owner->m_size = m_owner->m_bytes.size();
        m_owner->m_writing = false;
        m_owner->NotifyModified();
    }

    void BulkData::NotifyModified()
    {
        m_modified = true;
        ++m_revision;
        m_onModified.Invoke();
    }

    std::vector<uint8_t> BulkData::ReadSource() const
    {
        std::ifstream stream(m_source, std::ios::binary);
        if (!stream) throw std::runtime_error("Cannot open bulk data: " + m_source.string());
        stream.seekg(static_cast<std::streamoff>(m_offset));
        std::vector<uint8_t> bytes(m_size);
        if (!bytes.empty()) stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!stream) throw std::runtime_error("Cannot read bulk data: " + m_source.string());
        return bytes;
    }

    void BulkData::Load()
    {
        if (m_loaded) return;
        m_bytes = ReadSource();
        m_loaded = true;
    }

    BulkData::ReadAccess BulkData::Read() { return ReadAccess(shared_from_this()); }
    BulkData::WriteAccess BulkData::Modify() { return WriteAccess(shared_from_this()); }

    void BulkData::Replace(std::vector<uint8_t> bytes)
    {
        if (m_writing || m_readers) throw std::logic_error("Bulk data is in use");
        m_bytes = std::move(bytes);
        m_size = m_bytes.size();
        m_loaded = true;
        NotifyModified();
    }

    bool BulkData::Unload()
    {
        if (m_writing || m_readers || m_modified || m_source.empty()) return false;
        std::vector<uint8_t>().swap(m_bytes);
        m_loaded = false;
        return true;
    }

    BulkDataPtr BulkData::Clone()
    {
        if (!m_loaded) return BulkDataManager::Create(ReadSource());
        auto access = Read();
        return BulkDataManager::Create(std::vector<uint8_t>(access.Bytes().begin(), access.Bytes().end()));
    }
}
