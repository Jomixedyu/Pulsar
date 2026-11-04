#pragma once
#include "Archive.h"

#include <variant>

namespace jxcorlib::ser
{
    using ArchivePathElement = std::variant<std::string, size_t>;
    using ArchivePath = std::vector<ArchivePathElement>;

    struct ArchiveChange
    {
        ArchivePath Path;
        std::unique_ptr<ArchiveValue> Before;
        std::unique_ptr<ArchiveValue> After;
    };

    class ArchiveDiff final
    {
    public:
        static bool Compare(const Archive& before, const Archive& after, ArchiveDiff& result);

        bool Apply(Archive& target, bool forward) const;
        bool IsEmpty() const { return m_changes.empty(); }
        const std::vector<ArchiveChange>& GetChanges() const { return m_changes; }

    private:
        std::vector<ArchiveChange> m_changes;
    };
}
