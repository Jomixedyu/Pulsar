#include "NodeAccessor.h"

#include <cassert>
#include <cmath>
#include <limits>

namespace jxcorlib::ser
{
    NodeAccessor NodeAccessor::CreateWriter(Value& root, ReferenceSerializer* references)
    {
        auto state = std::make_shared<State>();
        state->References = references;
        state->IsWriting = true;
        return NodeAccessor(&root, &root, std::move(state));
    }

    NodeAccessor NodeAccessor::CreateReader(const Value& root, ReferenceSerializer* references)
    {
        auto state = std::make_shared<State>();
        state->References = references;
        state->IsWriting = false;
        return NodeAccessor(&root, nullptr, std::move(state));
    }

    NodeAccessor::NodeAccessor(const Value* node, Value* writeNode, std::shared_ptr<State> state)
        : m_node(node), m_writeNode(writeNode), m_state(std::move(state))
    {
    }

    NodeAccessor NodeAccessor::Child(const Value* node, Value* writeNode) const
    {
        return NodeAccessor(node, writeNode, m_state);
    }

    ValueType NodeAccessor::Type() const
    {
        return m_node ? m_node->GetType() : ValueType::Invalid;
    }

    NodeAccessor NodeAccessor::Field(std::string_view name)
    {
        if (!m_node || !m_state) return Child(nullptr, nullptr);

        if (m_node->GetType() != ValueType::Object) return Child(nullptr, nullptr);

        if (IsWriting())
        {
            auto* field = &m_writeNode->AddField(name);
            return Child(field, field);
        }
        const auto* field = m_node->FindField(name);
        return Child(field, nullptr);
    }

    NodeAccessor NodeAccessor::Element(size_t index)
    {
        if (!m_node || !m_state) return Child(nullptr, nullptr);

        if (m_node->GetType() != ValueType::Array) return Child(nullptr, nullptr);
        if (IsWriting())
        {
            if (m_writeNode->GetSize() <= index)
                m_writeNode->Resize(index + 1);
            auto* element = m_writeNode->At(index);
            return Child(element, element);
        }

        const auto* element = m_node->At(index);
        return Child(element, nullptr);
    }

    bool NodeAccessor::PrepareObject()
    {
        if (!m_node || !m_state) return false;
        if (IsWriting())
        {
            if (m_node->GetType() != ValueType::Object)
                m_writeNode->SetObject();
            return true;
        }
        return m_node->GetType() == ValueType::Object;
    }

    bool NodeAccessor::PrepareArray(size_t& count)
    {
        if (!m_node || !m_state) return false;
        if (IsWriting())
        {
            if (m_node->GetType() != ValueType::Array)
                m_writeNode->SetArray();
            m_writeNode->Resize(count);
            return true;
        }
        if (m_node->GetType() == ValueType::Array)
        {
            count = m_node->GetSize();
            return true;
        }
        return false;
    }

    size_t NodeAccessor::Size() const
    {
        return m_node ? m_node->GetSize() : 0;
    }

    bool NodeAccessor::TryRead(int64_t& v)
    {
        assert(IsReading());
        if (!IsReading())
        {
            return false;
        }
        if (m_node)
        {
            if (m_node->TryGet(v)) return true;
            uint64_t unsignedValue = 0;
            if (m_node->TryGet(unsignedValue) && unsignedValue <= static_cast<uint64_t>(std::numeric_limits<int64_t>::max()))
            {
                v = static_cast<int64_t>(unsignedValue);
                return true;
            }
            double doubleValue = 0;
            if (m_node->TryGet(doubleValue) && std::isfinite(doubleValue) &&
                std::trunc(doubleValue) == doubleValue && doubleValue >= -0x1p63 && doubleValue < 0x1p63)
            {
                v = static_cast<int64_t>(doubleValue);
                return true;
            }
        }
        return false;
    }

    bool NodeAccessor::TryRead(uint64_t& v)
    {
        assert(IsReading());
        if (!IsReading())
        {
            return false;
        }
        if (m_node)
        {
            if (m_node->TryGet(v)) return true;
            int64_t signedValue = 0;
            if (m_node->TryGet(signedValue) && signedValue >= 0)
            {
                v = static_cast<uint64_t>(signedValue);
                return true;
            }
            double doubleValue = 0;
            if (m_node->TryGet(doubleValue) && std::isfinite(doubleValue) &&
                std::trunc(doubleValue) == doubleValue && doubleValue >= 0 && doubleValue < 0x1p64)
            {
                v = static_cast<uint64_t>(doubleValue);
                return true;
            }
        }
        return false;
    }

    bool NodeAccessor::TryRead(double& v)
    {
        assert(IsReading());
        if (!IsReading())
        {
            return false;
        }
        if (m_node)
        {
            if (m_node->TryGet(v)) return true;
            int64_t signedValue = 0;
            if (m_node->TryGet(signedValue))
            {
                v = static_cast<double>(signedValue);
                return true;
            }
            uint64_t unsignedValue = 0;
            if (m_node->TryGet(unsignedValue))
            {
                v = static_cast<double>(unsignedValue);
                return true;
            }
        }
        return false;
    }

    bool NodeAccessor::TryRead(bool& v)
    {
        assert(IsReading());
        if (!IsReading())
        {
            return false;
        }
        if (m_node && m_node->TryGet(v)) return true;
        return false;
    }

    bool NodeAccessor::TryRead(std::string& v)
    {
        assert(IsReading());
        if (!IsReading())
        {
            return false;
        }
        if (m_node && m_node->TryGet(v)) return true;
        return false;
    }

    bool NodeAccessor::TryRead(index_string& v)
    {
        std::string text;
        if (!TryRead(text)) return false;
        v = index_string(std::move(text));
        return true;
    }

    void NodeAccessor::Write(int64_t v) { assert(IsWriting() && m_writeNode); if (IsWriting() && m_writeNode) m_writeNode->Set(v); }
    void NodeAccessor::Write(uint64_t v) { assert(IsWriting() && m_writeNode); if (IsWriting() && m_writeNode) m_writeNode->Set(v); }
    void NodeAccessor::Write(double v) { assert(IsWriting() && m_writeNode); if (IsWriting() && m_writeNode) m_writeNode->Set(v); }
    void NodeAccessor::Write(bool v) { assert(IsWriting() && m_writeNode); if (IsWriting() && m_writeNode) m_writeNode->Set(v); }
    void NodeAccessor::Write(std::string_view v) { assert(IsWriting() && m_writeNode); if (IsWriting() && m_writeNode) m_writeNode->Set(std::string(v)); }
    void NodeAccessor::Write(const std::string& v) { Write(std::string_view(v)); }
    void NodeAccessor::Write(const index_string& v) { Write(v.to_string()); }

    void NodeAccessor::WriteNull()
    {
        assert(IsWriting() && m_writeNode);
        if (IsWriting() && m_writeNode) m_writeNode->SetNull();
    }

    void NodeAccessor::ReadNull()
    {
        assert(IsReading());
    }

    std::vector<std::string> NodeAccessor::GetFieldNames() const
    {
        return m_node ? m_node->GetFieldNames() : std::vector<std::string>{};
    }
}
