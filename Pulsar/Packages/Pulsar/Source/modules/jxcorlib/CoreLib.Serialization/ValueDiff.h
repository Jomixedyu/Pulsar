#pragma once
#include "Value.h"

#include <variant>

namespace jxcorlib::ser
{
    using ValuePathElement = std::variant<std::string, size_t>;
    using ValuePath = std::vector<ValuePathElement>;

    struct ValueChange
    {
        ValuePath Path;
        std::unique_ptr<Value> Before;
        std::unique_ptr<Value> After;
    };

    class ValueDiff final
    {
    public:
        static ValueDiff Compare(const Value& before, const Value& after);

        bool Apply(Value& target, bool forward) const;
        bool IsEmpty() const { return m_changes.empty(); }
        const std::vector<ValueChange>& GetChanges() const { return m_changes; }

    private:
        std::vector<ValueChange> m_changes;
    };
}
