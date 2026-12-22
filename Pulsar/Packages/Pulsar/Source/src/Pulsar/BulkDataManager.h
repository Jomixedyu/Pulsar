#pragma once
#include "BulkData.h"
#include <functional>
#include <unordered_map>

namespace pulsar
{
    class BulkDataManager final
    {
    public:
        BulkDataManager() = default;
        ~BulkDataManager();
        BulkDataManager(const BulkDataManager&) = delete;
        BulkDataManager& operator=(const BulkDataManager&) = delete;
        std::function<void()> OnModified;

        static BulkDataPtr Create(std::vector<uint8_t> bytes = {}, BulkDataId id = {});
        BulkDataPtr Get(BulkDataId id);
        void Reference(const BulkDataPtr& data);
        void ClearPendingSave();
        bool Open(const std::filesystem::path& path);
        bool Stage(const std::filesystem::path& path);
        void Commit(const std::filesystem::path& path);
        void Relocate(const std::filesystem::path& path);
        void LoadBeforeDetach();
        void DetachStorage();

    private:
        void Track(const BulkDataPtr& data);
        void ClearLiveData();

        struct Entry
        {
            BulkDataId Id;
            uint64_t Offset = 0;
            uint64_t Size = 0;
        };
        std::filesystem::path m_path;
        std::unordered_map<BulkDataId, Entry> m_entries;
        std::unordered_map<BulkDataId, std::weak_ptr<BulkData>> m_live;
        std::unordered_map<BulkDataId, BulkDataPtr> m_references;
        std::vector<Entry> m_staged;
    };
}
