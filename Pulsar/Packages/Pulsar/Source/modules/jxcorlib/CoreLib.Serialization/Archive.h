#pragma once
#include "ArchiveValue.h"
#include <CoreLib/Object.h>
#include <CoreLib/index_string.hpp>

#include <memory>

namespace jxcorlib
{
    class Type;
}

namespace jxcorlib::ser
{
    // A lightweight, copyable read/write context positioned at one value node.
    class Archive final
    {
        struct State
        {
            bool IsWriting;
            bool Failed = false;
            std::shared_ptr<ArchiveValue> OwnedRoot;
        };

    public:
        static Archive CreateWriter();
        static Archive CreateWriter(ArchiveValue& root);
        static Archive CreateReader(const ArchiveValue& root);
        static Archive CreateReader(const Archive& archive);

        Archive() = default;

        bool IsWriting() const { return m_state && m_state->IsWriting; }
        bool IsReading() const { return m_state && !m_state->IsWriting; }
        bool IsValid() const { return m_node != nullptr; }
        bool HasError() const { return m_state && m_state->Failed; }
        void Fail() { if (m_state) m_state->Failed = true; }
        ArchiveValueType Type() const;
        bool IsNull() const { return Type() == ArchiveValueType::Null; }
        const ArchiveValue* GetValue() const { return m_node; }
        ArchiveValue* GetMutableValue() const { return m_writeNode; }

        Archive Field(std::string_view name);
        Archive Element(size_t index);

        // Writing: selects/creates the requested structure.
        // Reading: validates the existing structure. Array also returns its size.
        bool Object();
        bool Array(size_t& count);
        size_t Size() const;

        bool TryRead(int64_t& v);
        bool TryRead(uint64_t& v);
        bool TryRead(double& v);
        bool TryRead(bool& v);
        bool TryRead(std::string& v);
        bool TryRead(index_string& v);

        void Write(int64_t v);
        void Write(uint64_t v);
        void Write(double v);
        void Write(bool v);
        void Write(std::string_view v);
        void Write(const std::string& v);
        void Write(const index_string& v);

        void WriteNull();
        void ReadNull();

        std::vector<std::string> GetFieldNames() const;

    private:
        Archive(const ArchiveValue* node, ArchiveValue* writeNode, std::shared_ptr<State> state);
        Archive Child(const ArchiveValue* node, ArchiveValue* writeNode) const;

        const ArchiveValue* m_node = nullptr;
        ArchiveValue* m_writeNode = nullptr;
        std::shared_ptr<State> m_state;
    };
}
