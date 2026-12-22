#include "ValueDiff.h"

#include <algorithm>

namespace jxcorlib::ser
{
    namespace
    {
        void CollectChanges(const Value* before, const Value* after,
            ValuePath& path, std::vector<ValueChange>& changes)
        {
            if (before && after && before->Equals(*after)) return;

            if (before && after && before->GetType() == ValueType::Object &&
                after->GetType() == ValueType::Object)
            {
                auto names = before->GetFieldNames();
                auto afterNames = after->GetFieldNames();
                names.insert(names.end(), afterNames.begin(), afterNames.end());
                std::sort(names.begin(), names.end());
                names.erase(std::unique(names.begin(), names.end()), names.end());
                for (const auto& name : names)
                {
                    path.emplace_back(name);
                    CollectChanges(before->FindField(name), after->FindField(name), path, changes);
                    path.pop_back();
                }
                return;
            }

            if (before && after && before->GetType() == ValueType::Array &&
                after->GetType() == ValueType::Array && before->GetSize() == after->GetSize())
            {
                for (size_t index = 0; index < before->GetSize(); ++index)
                {
                    path.emplace_back(index);
                    CollectChanges(before->At(index), after->At(index), path, changes);
                    path.pop_back();
                }
                return;
            }

            ValueChange change;
            change.Path = path;
            if (before) change.Before = before->Clone();
            if (after) change.After = after->Clone();
            changes.push_back(std::move(change));
        }

        bool ApplyChange(Value& root, const ValueChange& change, bool forward)
        {
            const auto* expected = forward ? change.Before.get() : change.After.get();
            const auto* replacement = forward ? change.After.get() : change.Before.get();
            if (change.Path.empty())
            {
                if (!expected || !replacement || !root.Equals(*expected)) return false;
                root.Assign(*replacement);
                return true;
            }

            Value* parent = &root;
            for (size_t index = 0; index + 1 < change.Path.size(); ++index)
            {
                const auto& part = change.Path[index];
                if (const auto* name = std::get_if<std::string>(&part))
                    parent = parent->FindField(*name);
                else
                    parent = parent->At(std::get<size_t>(part));
                if (!parent) return false;
            }

            const auto& last = change.Path.back();
            if (const auto* name = std::get_if<std::string>(&last))
            {
                if (parent->GetType() != ValueType::Object) return false;
                auto* current = parent->FindField(*name);
                if ((current == nullptr) != (expected == nullptr) ||
                    (current && !current->Equals(*expected))) return false;
                if (!replacement) return parent->RemoveField(*name);
                parent->AddField(*name).Assign(*replacement);
                return true;
            }

            auto* current = parent->At(std::get<size_t>(last));
            if (!current || !expected || !replacement || !current->Equals(*expected)) return false;
            current->Assign(*replacement);
            return true;
        }
    }

    ValueDiff ValueDiff::Compare(const Value& before, const Value& after)
    {
        ValueDiff diff;
        ValuePath path;
        CollectChanges(&before, &after, path, diff.m_changes);
        return diff;
    }

    bool ValueDiff::Apply(Value& target, bool forward) const
    {
        auto candidate = target.Clone();
        if (forward)
        {
            for (const auto& change : m_changes)
                if (!ApplyChange(*candidate, change, true)) return false;
        }
        else
        {
            for (auto change = m_changes.rbegin(); change != m_changes.rend(); ++change)
                if (!ApplyChange(*candidate, *change, false)) return false;
        }
        target = std::move(*candidate);
        return true;
    }
}
