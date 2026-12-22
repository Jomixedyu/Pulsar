#include <PulsarEd/Undo.h>

#include <utility>

namespace pulsared
{
    namespace
    {
        UndoResult ApplyAction(UndoAction& action, bool undo) noexcept
        {
            try
            {
                return undo ? action.Undo() : action.Redo();
            }
            catch (...)
            {
                return UndoResult::Inconsistent;
            }
        }
    }

    UndoAction::UndoAction(std::string name) : m_name(std::move(name)) {}
    std::string_view UndoAction::GetName() const noexcept { return m_name; }
    UndoGroup::UndoGroup(std::string name) : UndoAction(std::move(name)) {}

    bool UndoGroup::Add(std::unique_ptr<UndoAction> action)
    {
        if (!action || m_isApplying)
            return false;
        m_actions.push_back(std::move(action));
        return true;
    }

    bool UndoGroup::IsEmpty() const noexcept { return m_actions.empty(); }

    UndoResult UndoGroup::Undo()
    {
        if (m_isApplying)
            return UndoResult::Failed;
        m_isApplying = true;
        for (size_t index = m_actions.size(); index > 0;)
        {
            --index;
            const auto result = ApplyAction(*m_actions[index], true);
            if (result != UndoResult::Success)
            {
                if (result == UndoResult::Failed)
                {
                    for (size_t rollback_index = index + 1; rollback_index < m_actions.size(); ++rollback_index)
                    {
                        if (ApplyAction(*m_actions[rollback_index], false) != UndoResult::Success)
                        {
                            m_isApplying = false;
                            return UndoResult::Inconsistent;
                        }
                    }
                }
                m_isApplying = false;
                return result;
            }
        }
        m_isApplying = false;
        return UndoResult::Success;
    }

    UndoResult UndoGroup::Redo()
    {
        if (m_isApplying)
            return UndoResult::Failed;
        m_isApplying = true;
        for (size_t index = 0; index < m_actions.size(); ++index)
        {
            const auto result = ApplyAction(*m_actions[index], false);
            if (result != UndoResult::Success)
            {
                if (result == UndoResult::Failed)
                {
                    for (size_t rollback_index = index; rollback_index > 0;)
                    {
                        --rollback_index;
                        if (ApplyAction(*m_actions[rollback_index], true) != UndoResult::Success)
                        {
                            m_isApplying = false;
                            return UndoResult::Inconsistent;
                        }
                    }
                }
                m_isApplying = false;
                return result;
            }
        }
        m_isApplying = false;
        return UndoResult::Success;
    }

    bool UndoStack::Push(std::unique_ptr<UndoAction> action)
    {
        if (!action || m_isApplying || m_isInconsistent)
            return false;
        m_isApplying = true;
        try
        {
            if (m_position == m_actions.size())
                m_actions.push_back(std::move(action));
            else
            {
                m_actions[m_position] = std::move(action);
                m_actions.erase(m_actions.begin() + m_position + 1, m_actions.end());
            }
        }
        catch (...)
        {
            m_isApplying = false;
            throw;
        }
        ++m_position;
        m_isApplying = false;
        return true;
    }

    UndoResult UndoStack::Undo()
    {
        if (!CanUndo())
            return UndoResult::Failed;
        m_isApplying = true;
        const auto result = ApplyAction(*m_actions[m_position - 1], true);
        if (result == UndoResult::Success)
            --m_position;
        else if (result == UndoResult::Inconsistent)
            m_isInconsistent = true;
        m_isApplying = false;
        return result;
    }

    UndoResult UndoStack::Redo()
    {
        if (!CanRedo())
            return UndoResult::Failed;
        m_isApplying = true;
        const auto result = ApplyAction(*m_actions[m_position], false);
        if (result == UndoResult::Success)
            ++m_position;
        else if (result == UndoResult::Inconsistent)
            m_isInconsistent = true;
        m_isApplying = false;
        return result;
    }

    bool UndoStack::Clear()
    {
        if (m_isApplying)
            return false;
        m_isApplying = true;
        m_actions.clear();
        m_position = 0;
        m_isInconsistent = false;
        m_isApplying = false;
        return true;
    }

    bool UndoStack::CanUndo() const noexcept
    {
        return !m_isApplying && !m_isInconsistent && m_position > 0;
    }

    bool UndoStack::CanRedo() const noexcept
    {
        return !m_isApplying && !m_isInconsistent && m_position < m_actions.size();
    }

    bool UndoStack::IsInconsistent() const noexcept { return m_isInconsistent; }

    std::string_view UndoStack::GetUndoName() const noexcept
    {
        return CanUndo() ? m_actions[m_position - 1]->GetName() : std::string_view{};
    }

    std::string_view UndoStack::GetRedoName() const noexcept
    {
        return CanRedo() ? m_actions[m_position]->GetName() : std::string_view{};
    }
}
