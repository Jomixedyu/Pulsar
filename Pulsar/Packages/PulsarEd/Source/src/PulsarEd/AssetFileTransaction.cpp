#include "AssetFileTransaction.h"

namespace pulsared
{
    AssetFileTransactionResult CommitAssetFiles(const std::vector<AssetFileUpdate>& updates, std::string_view transactionId)
    {
        struct Entry
        {
            AssetFileUpdate Update;
            std::filesystem::path Backup;
            bool Existed = false;
            bool BackedUp = false;
            bool Touched = false;
        };

        std::vector<Entry> entries;
        std::error_code error;
        for (const auto& update : updates)
        {
            Entry entry;
            entry.Update = update;
            entry.Backup = update.Target;
            entry.Backup += ".backup-" + std::string(transactionId);
            entry.Existed = std::filesystem::exists(update.Target, error);
            if (error) return { false, "Failed to inspect " + update.Target.string() + ": " + error.message() };
            if (update.CreateOnly && entry.Existed) return { false, "Asset file already exists: " + update.Target.string() };
            if (update.Staged && !std::filesystem::is_regular_file(*update.Staged, error))
                return { false, "Missing staged file " + update.Staged->string() };
            if (error) return { false, "Failed to inspect staged file: " + error.message() };
            entries.push_back(std::move(entry));
        }

        for (auto& entry : entries)
        {
            if (!entry.Existed) continue;
            std::filesystem::copy_file(entry.Update.Target, entry.Backup, std::filesystem::copy_options::none, error);
            if (error)
            {
                const auto message = "Failed to back up " + entry.Update.Target.string() + ": " + error.message();
                for (const auto& previous : entries)
                {
                    if (previous.BackedUp)
                    {
                        std::error_code cleanupError;
                        std::filesystem::remove(previous.Backup, cleanupError);
                    }
                }
                return { false, message };
            }
            entry.BackedUp = true;
        }

        for (auto& entry : entries)
        {
            entry.Touched = true;
            if (entry.Update.Staged)
                std::filesystem::copy_file(*entry.Update.Staged, entry.Update.Target,
                    entry.Update.CreateOnly ? std::filesystem::copy_options::none : std::filesystem::copy_options::overwrite_existing, error);
            else
                std::filesystem::remove(entry.Update.Target, error);
            if (!error) continue;

            if (entry.Update.CreateOnly && error == std::errc::file_exists) entry.Touched = false;
            auto message = "Failed to commit " + entry.Update.Target.string() + ": " + error.message();
            bool rollbackFailed = false;
            for (auto rollback = entries.rbegin(); rollback != entries.rend(); ++rollback)
            {
                if (!rollback->Touched) continue;
                std::error_code rollbackError;
                if (rollback->Existed)
                    std::filesystem::copy_file(rollback->Backup, rollback->Update.Target,
                        std::filesystem::copy_options::overwrite_existing, rollbackError);
                else
                    std::filesystem::remove(rollback->Update.Target, rollbackError);
                if (rollbackError)
                {
                    rollbackFailed = true;
                    message += "; rollback failed for " + rollback->Update.Target.string() + ": " + rollbackError.message();
                }
            }
            if (rollbackFailed)
            {
                for (const auto& backup : entries)
                    if (backup.BackedUp) message += "; backup retained: " + backup.Backup.string();
                return { false, message };
            }
            for (const auto& backup : entries)
            {
                if (backup.BackedUp)
                {
                    std::error_code cleanupError;
                    std::filesystem::remove(backup.Backup, cleanupError);
                }
            }
            return { false, message };
        }

        std::string warning;
        for (const auto& entry : entries)
        {
            if (!entry.BackedUp) continue;
            std::filesystem::remove(entry.Backup, error);
            if (error) warning += "Failed to remove backup " + entry.Backup.string() + ": " + error.message() + "; ";
        }
        return { true, warning };
    }
}
