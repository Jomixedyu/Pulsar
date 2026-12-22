#pragma once
#include "Value.h"
#include <CoreLib/index_string.hpp>

#include <memory>

namespace jxcorlib { class Object; }

namespace jxcorlib::ser
{
    class NodeAccessor;

    class ReferenceSerializer
    {
    public:
        virtual ~ReferenceSerializer() = default;
        virtual void WriteReference(NodeAccessor node, Object* object) = 0;
        virtual Object* ReadReference(NodeAccessor node) = 0;
    };

    class NodeAccessor final
    {
        struct State
        {
            bool IsWriting;
            bool Failed = false;
            ReferenceSerializer* References = nullptr;
        };

    public:
        static NodeAccessor CreateWriter(Value& root, ReferenceSerializer* references = nullptr);
        static NodeAccessor CreateReader(const Value& root, ReferenceSerializer* references = nullptr);

        NodeAccessor() = default;

        ReferenceSerializer* GetReferences() const { return m_state ? m_state->References : nullptr; }
        bool IsWriting() const { return m_state && m_state->IsWriting; }
        bool IsReading() const { return m_state && !m_state->IsWriting; }
        bool IsValid() const { return m_node != nullptr; }
        bool HasError() const { return m_state && m_state->Failed; }
        void Fail() { if (m_state) m_state->Failed = true; }
        ValueType Type() const;
        bool IsNull() const { return Type() == ValueType::Null; }

        NodeAccessor Field(std::string_view name);
        NodeAccessor Element(size_t index);

        // Writing: selects/creates the requested structure.
        // Reading: validates the existing structure. Array also returns its size.
        bool PrepareObject();
        bool PrepareArray(size_t& count);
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
        NodeAccessor(const Value* node, Value* writeNode, std::shared_ptr<State> state);
        NodeAccessor Child(const Value* node, Value* writeNode) const;

        const Value* m_node = nullptr;
        Value* m_writeNode = nullptr;
        std::shared_ptr<State> m_state;
    };
}
