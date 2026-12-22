#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace pulsared
{
    struct AssetFileUpdate
    {
        std::filesystem::path Target;
        std::optional<std::filesystem::path> Staged;
        bool CreateOnly = false;
    };

    struct AssetFileTransactionResult
    {
        bool Succeeded = false;
        std::string Message;
    };

    AssetFileTransactionResult CommitAssetFiles(const std::vector<AssetFileUpdate>& updates, std::string_view transactionId);
}
