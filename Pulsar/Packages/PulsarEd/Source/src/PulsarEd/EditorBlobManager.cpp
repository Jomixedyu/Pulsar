#include "EditorBlobManager.h"
#include "AssetDatabase.h"

#include <fstream>
#include <limits>

namespace pulsared
{
    namespace
    {
        thread_local jxcorlib::guid_t g_currentAssetId;

        std::filesystem::path GetBlobPath(jxcorlib::guid_t assetId, bool temporary)
        {
            const auto assetPath = AssetDatabase::GetPathByGuid(assetId);
            if (assetPath.empty()) return {};
            auto path = AssetDatabase::AssetPathToPhysicsPath(assetPath);
            path.replace_extension(".pblob");
            if (temporary) path += ".tmp";
            return path;
        }
    }

    EditorBlobManager::AssetScope::AssetScope(jxcorlib::guid_t assetId)
        : m_previous(g_currentAssetId)
    {
        g_currentAssetId = assetId;
    }

    EditorBlobManager::AssetScope::~AssetScope()
    {
        g_currentAssetId = m_previous;
    }

    bool EditorBlobManager::Read(const jxcorlib::ser::ArchiveBlobHandle& handle, std::vector<uint8_t>& outData)
    {
        if (handle.Offset > static_cast<uint64_t>(std::numeric_limits<std::streamoff>::max()) ||
            handle.Size > static_cast<uint64_t>(std::numeric_limits<std::streamsize>::max()) ||
            handle.Size > std::vector<uint8_t>().max_size())
            return false;

        const auto assetId = g_currentAssetId.is_empty() ? handle.Id : g_currentAssetId;
        std::ifstream stream(GetBlobPath(assetId, false), std::ios::in | std::ios::binary);
        if (!stream.is_open()) return false;
        stream.seekg(static_cast<std::streamoff>(handle.Offset));
        if (!stream) return false;

        std::vector<uint8_t> parsed(static_cast<size_t>(handle.Size));
        if (!parsed.empty())
        {
            stream.read(reinterpret_cast<char*>(parsed.data()), static_cast<std::streamsize>(parsed.size()));
            if (!stream) return false;
        }
        outData = std::move(parsed);
        return true;
    }

    bool EditorBlobManager::Write(const void* data, size_t size, jxcorlib::ser::ArchiveBlobHandle& outHandle)
    {
        if ((size > 0 && !data) || size > static_cast<size_t>(std::numeric_limits<std::streamsize>::max()))
            return false;

        std::ofstream stream(GetBlobPath(outHandle.Id, true), std::ios::out | std::ios::app | std::ios::binary);
        if (!stream.is_open()) return false;
        const auto offset = stream.tellp();
        if (offset < 0) return false;
        if (size > 0)
        {
            stream.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
            if (!stream) return false;
        }
        stream.close();
        if (!stream) return false;
        outHandle.Offset = static_cast<uint64_t>(offset);
        outHandle.Size = size;
        return true;
    }
}
