#pragma once
#include <CoreLib/Guid.h>
#include <CoreLib/Events.hpp>
#include <filesystem>
#include <memory>
#include <span>
#include <vector>

namespace pulsar
{
    using BulkDataId = jxcorlib::guid_t;
    class BulkDataManager;

    class BulkData final : public std::enable_shared_from_this<BulkData>
    {
    public:
        class ReadAccess final
        {
        public:
            ReadAccess(ReadAccess&&) noexcept = default;
            ReadAccess(const ReadAccess&) = delete;
            ReadAccess& operator=(const ReadAccess&) = delete;
            ~ReadAccess();
            std::span<const uint8_t> Bytes() const { return m_owner->m_bytes; }
            const uint8_t* data() const { return m_owner->m_bytes.data(); }
            size_t size() const { return m_owner->m_bytes.size(); }
        private:
            friend class BulkData;
            explicit ReadAccess(std::shared_ptr<BulkData> owner);
            std::shared_ptr<BulkData> m_owner;
        };

        class WriteAccess final
        {
        public:
            WriteAccess(WriteAccess&&) noexcept = default;
            WriteAccess(const WriteAccess&) = delete;
            WriteAccess& operator=(const WriteAccess&) = delete;
            ~WriteAccess();
            std::vector<uint8_t>& Bytes() { return m_owner->m_bytes; }
        private:
            friend class BulkData;
            explicit WriteAccess(std::shared_ptr<BulkData> owner);
            std::shared_ptr<BulkData> m_owner;
        };

        BulkData(const BulkData&) = delete;
        BulkData& operator=(const BulkData&) = delete;
        BulkDataId GetId() const { return m_id; }
        size_t GetSize() const { return m_loaded ? m_bytes.size() : m_size; }
        bool IsLoaded() const { return m_loaded; }
        bool IsModified() const { return m_modified; }
        uint64_t GetRevision() const { return m_revision; }
        ReadAccess Read();
        WriteAccess Modify();
        void Replace(std::vector<uint8_t> bytes);
        bool Unload();
        std::shared_ptr<BulkData> Clone();

    private:
        friend class BulkDataManager;
        explicit BulkData(BulkDataId id) : m_id(id) {}
        std::vector<uint8_t> ReadSource() const;
        void Load();
        void NotifyModified();
        jxcorlib::Action<> m_onModified;
        uint64_t m_revision = 0;
        BulkDataId m_id;
        std::vector<uint8_t> m_bytes;
        std::filesystem::path m_source;
        uint64_t m_offset = 0;
        size_t m_size = 0;
        size_t m_readers = 0;
        bool m_writing = false;
        bool m_loaded = true;
        bool m_modified = true;
    };

    using BulkDataPtr = std::shared_ptr<BulkData>;
}
