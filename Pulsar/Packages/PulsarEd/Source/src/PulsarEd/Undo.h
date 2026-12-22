#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace pulsared
{
    enum class UndoResult
    {
        Success,
        Failed,
        Inconsistent,
    };

    class UndoAction
    {
    public:
        explicit UndoAction(std::string name);
        virtual ~UndoAction() = default;
        UndoAction(const UndoAction&) = delete;
        UndoAction& operator=(const UndoAction&) = delete;

        std::string_view GetName() const noexcept;
        virtual UndoResult Undo() = 0;
        virtual UndoResult Redo() = 0;

    private:
        std::string m_name;
    };

    class UndoGroup final : public UndoAction
    {
    public:
        explicit UndoGroup(std::string name);
        bool Add(std::unique_ptr<UndoAction> action);
        bool IsEmpty() const noexcept;
        UndoResult Undo() override;
        UndoResult Redo() override;

    private:
        std::vector<std::unique_ptr<UndoAction>> m_actions;
        bool m_isApplying = false;
    };

    class UndoStack final
    {
    public:
        UndoStack() = default;
        UndoStack(const UndoStack&) = delete;
        UndoStack& operator=(const UndoStack&) = delete;

        bool Push(std::unique_ptr<UndoAction> action);
        UndoResult Undo();
        UndoResult Redo();
        bool Clear();
        bool CanUndo() const noexcept;
        bool CanRedo() const noexcept;
        bool IsInconsistent() const noexcept;
        std::string_view GetUndoName() const noexcept;
        std::string_view GetRedoName() const noexcept;

    private:
        std::vector<std::unique_ptr<UndoAction>> m_actions;
        size_t m_position = 0;
        bool m_isApplying = false;
        bool m_isInconsistent = false;
    };
}
