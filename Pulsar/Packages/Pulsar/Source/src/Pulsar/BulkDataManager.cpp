#include "BulkDataManager.h"
#include <algorithm>
#include <array>
#include <fstream>
#include <limits>
#include <stdexcept>

namespace pulsar
{
    namespace
    {
        constexpr std::array<char, 8> Magic = {'P', 'B', 'U', 'L', 'K', '0', '0', '1'};
        constexpr uint64_t HeaderSize = 16;
        constexpr uint64_t EntrySize = 32;

        template<typename T>
        void WriteInteger(std::ostream& stream, T value)
        {
            for (size_t index = 0; index < sizeof(T); ++index)
                stream.put(static_cast<char>((value >> (index * 8)) & 255));
        }

        template<typename T>
        T ReadInteger(std::istream& stream)
        {
            T value = 0;
            for (size_t index = 0; index < sizeof(T); ++index)
            {
                auto byte = stream.get();
                if (byte == std::char_traits<char>::eof()) throw std::runtime_error("Truncated bulk index");
                value |= static_cast<T>(static_cast<uint8_t>(byte)) << (index * 8);
            }
            return value;
        }
    }

    BulkDataManager::~BulkDataManager()
    {
        ClearLiveData();
    }

    void BulkDataManager::Track(const BulkDataPtr& data)
    {
        m_live[data->GetId()] = data;
        data->m_onModified.AddListener(this, [this]()
        {
            if (OnModified) OnModified();
        });
    }

    void BulkDataManager::ClearLiveData()
    {
        for (const auto& [id, weak] : m_live)
            if (auto data = weak.lock()) data->m_onModified.RemoveListenerByInstance(this);
        m_live.clear();
    }

    BulkDataPtr BulkDataManager::Create(std::vector<uint8_t> bytes, BulkDataId id)
    {
        if (id.is_empty()) id = BulkDataId::create_new();
        auto data = BulkDataPtr(new BulkData(id));
        data->Replace(std::move(bytes));
        return data;
    }

    BulkDataPtr BulkDataManager::Get(BulkDataId id)
    {
        if (id.is_empty()) return {};
        if (auto found = m_live.find(id); found != m_live.end())
            if (auto data = found->second.lock()) return data;
        auto found = m_entries.find(id);
        if (found == m_entries.end()) return {};
        auto data = BulkDataPtr(new BulkData(id));
        data->m_source = m_path;
        data->m_offset = found->second.Offset;
        data->m_size = static_cast<size_t>(found->second.Size);
        data->m_loaded = false;
        data->m_modified = false;
        Track(data);
        return data;
    }

    void BulkDataManager::Reference(const BulkDataPtr& data)
    {
        if (!data) return;
        if (auto found = m_references.find(data->GetId()); found != m_references.end() && found->second != data)
            throw std::invalid_argument("Duplicate bulk data ID");
        m_references[data->GetId()] = data;
    }

    void BulkDataManager::ClearPendingSave()
    {
        m_references.clear();
        m_staged.clear();
    }

    bool BulkDataManager::Open(const std::filesystem::path& path)
    {
        try
        {
            std::error_code error;
            if (!std::filesystem::exists(path, error))
            {
                if (error) return false;
                m_path = path;
                m_entries.clear();
                ClearLiveData();
                return true;
            }
            auto fileSize = std::filesystem::file_size(path);
            if (fileSize < HeaderSize) return false;
            std::ifstream stream(path, std::ios::binary);
            std::array<char, 8> magic{};
            stream.read(magic.data(), magic.size());
            if (!stream || magic != Magic) return false;
            const auto count = ReadInteger<uint64_t>(stream);
            if (count > (fileSize - HeaderSize) / EntrySize) return false;
            const auto dataStart = HeaderSize + EntrySize * count;
            std::unordered_map<BulkDataId, Entry> entries;
            std::vector<std::pair<uint64_t, uint64_t>> ranges;
            for (uint64_t index = 0; index < count; ++index)
            {
                Entry entry;
                entry.Id.x = ReadInteger<uint32_t>(stream);
                entry.Id.y = ReadInteger<uint32_t>(stream);
                entry.Id.z = ReadInteger<uint32_t>(stream);
                entry.Id.w = ReadInteger<uint32_t>(stream);
                entry.Offset = ReadInteger<uint64_t>(stream);
                entry.Size = ReadInteger<uint64_t>(stream);
                if (entry.Id.is_empty() || entry.Offset < dataStart || entry.Offset > fileSize ||
                    entry.Size > fileSize - entry.Offset || entry.Size > std::vector<uint8_t>().max_size() ||
                    entry.Offset > static_cast<uint64_t>(std::numeric_limits<std::streamoff>::max()) ||
                    entry.Size > static_cast<uint64_t>(std::numeric_limits<std::streamsize>::max()) ||
                    !entries.emplace(entry.Id, entry).second) return false;
                if (entry.Size) ranges.emplace_back(entry.Offset, entry.Offset + entry.Size);
            }
            std::ranges::sort(ranges);
            for (size_t index = 1; index < ranges.size(); ++index)
                if (ranges[index].first < ranges[index - 1].second) return false;
            m_path = path;
            m_entries = std::move(entries);
            ClearLiveData();
            return true;
        }
        catch (const std::exception&) { return false; }
    }

    bool BulkDataManager::Stage(const std::filesystem::path& path)
    {
        try
        {
            if (!m_path.empty() && std::filesystem::absolute(path).lexically_normal() == std::filesystem::absolute(m_path).lexically_normal()) return false;
            m_staged.clear();
            uint64_t offset = HeaderSize + EntrySize * m_references.size();
            for (const auto& [id, data] : m_references)
            {
                if (data->m_writing) return false;
                m_staged.push_back({id, 0, static_cast<uint64_t>(data->GetSize())});
            }
            std::ranges::sort(m_staged, {}, [](const Entry& entry) { return entry.Id.to_string(); });
            for (auto& entry : m_staged)
            {
                if (entry.Size > static_cast<uint64_t>(std::numeric_limits<std::streamoff>::max()) - offset) return false;
                entry.Offset = offset;
                offset += entry.Size;
            }
            for (const auto& [id, weak] : m_live)
                if (!m_references.contains(id))
                    if (auto data = weak.lock(); data && data->m_source == m_path) data->Load();
            std::ofstream stream(path, std::ios::binary | std::ios::trunc);
            stream.write(Magic.data(), Magic.size());
            WriteInteger<uint64_t>(stream, m_staged.size());
            for (const auto& entry : m_staged)
            {
                WriteInteger(stream, entry.Id.x);
                WriteInteger(stream, entry.Id.y);
                WriteInteger(stream, entry.Id.z);
                WriteInteger(stream, entry.Id.w);
                WriteInteger(stream, entry.Offset);
                WriteInteger(stream, entry.Size);
            }
            for (const auto& entry : m_staged)
            {
                const auto& data = m_references.at(entry.Id);
                auto write = [&](std::span<const uint8_t> bytes)
                {
                    if (bytes.size() != entry.Size) return false;
                    if (!bytes.empty()) stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
                    return stream.good();
                };
                if (data->IsLoaded() ? !write(data->Read().Bytes()) : !write(data->ReadSource())) return false;
            }
            stream.close();
            return !stream.fail();
        }
        catch (const std::exception&) { return false; }
    }

    void BulkDataManager::Commit(const std::filesystem::path& path)
    {
        for (const auto& [id, weak] : m_live)
            if (!m_references.contains(id))
                if (auto data = weak.lock(); data && data->m_source == m_path)
                {
                    data->m_source.clear();
                    data->m_modified = true;
                }
        m_entries.clear();
        ClearLiveData();
        m_path = path;
        for (const auto& entry : m_staged)
        {
            m_entries.emplace(entry.Id, entry);
            auto& data = m_references.at(entry.Id);
            Track(data);
            data->m_source = path;
            data->m_offset = entry.Offset;
            data->m_size = static_cast<size_t>(entry.Size);
            data->m_modified = false;
        }
        ClearPendingSave();
    }

    void BulkDataManager::Relocate(const std::filesystem::path& path)
    {
        for (const auto& [id, weak] : m_live)
            if (auto data = weak.lock())
                if (data->m_source == m_path) data->m_source = path;
        m_path = path;
    }

    void BulkDataManager::LoadBeforeDetach()
    {
        for (const auto& [id, weak] : m_live)
            if (auto data = weak.lock(); data && data->m_source == m_path) data->Load();
    }

    void BulkDataManager::DetachStorage()
    {
        LoadBeforeDetach();
        for (const auto& [id, weak] : m_live)
            if (auto data = weak.lock(); data && data->m_source == m_path)
            {
                data->m_source.clear();
                data->m_modified = true;
            }
        ClearLiveData();
        m_entries.clear();
        m_path.clear();
    }
}
