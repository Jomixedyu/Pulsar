#include "Archive.h"

#include <cassert>
#include <cmath>
#include <limits>

namespace jxcorlib::ser
{
    Archive Archive::CreateWriter()
    {
        auto state = std::make_shared<State>();
        state->IsWriting = true;
        state->OwnedRoot = std::make_shared<ArchiveValue>();
        auto* root = state->OwnedRoot.get();
        return Archive(root, root, std::move(state));
    }

    Archive Archive::CreateWriter(ArchiveValue& root)
    {
        auto state = std::make_shared<State>();
        state->IsWriting = true;
        return Archive(&root, &root, std::move(state));
    }

    Archive Archive::CreateReader(const ArchiveValue& root)
    {
        auto state = std::make_shared<State>();
        state->IsWriting = false;
        return Archive(&root, nullptr, std::move(state));
    }

    Archive Archive::CreateReader(const Archive& archive)
    {
        auto state = std::make_shared<State>();
        state->IsWriting = false;
        if (archive.m_state) state->OwnedRoot = archive.m_state->OwnedRoot;
        return Archive(archive.m_node, nullptr, std::move(state));
    }

    Archive::Archive(const ArchiveValue* node, ArchiveValue* writeNode, std::shared_ptr<State> state)
        : m_node(node), m_writeNode(writeNode), m_state(std::move(state))
    {
    }

    Archive Archive::Child(const ArchiveValue* node, ArchiveValue* writeNode) const
    {
        return Archive(node, writeNode, m_state);
    }

    ArchiveValueType Archive::Type() const
    {
        return m_node ? m_node->GetType() : ArchiveValueType::Invalid;
    }

    Archive Archive::Field(std::string_view name)
    {
        if (!m_node || !m_state) return Child(nullptr, nullptr);

        if (IsWriting() && m_node->IsNull()) m_writeNode->SetObject();
        if (m_node->GetType() != ArchiveValueType::Object) return Child(nullptr, nullptr);

        if (IsWriting())
        {
            auto* field = m_writeNode->CreateField(name);
            return Child(field, field);
        }
        const auto* field = m_node->FindField(name);
        return Child(field, nullptr);
    }

    Archive Archive::Element(size_t index)
    {
        if (!m_node || !m_state) return Child(nullptr, nullptr);

        if (m_node->GetType() != ArchiveValueType::Array) return Child(nullptr, nullptr);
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

    bool Archive::Object()
    {
        if (!m_node || !m_state) return false;
        if (IsWriting())
        {
            if (m_node->GetType() != ArchiveValueType::Object)
                m_writeNode->SetObject();
            return true;
        }
        return m_node->GetType() == ArchiveValueType::Object;
    }

    bool Archive::Array(size_t& count)
    {
        if (!m_node || !m_state) return false;
        if (IsWriting())
        {
            if (m_node->GetType() != ArchiveValueType::Array)
                m_writeNode->SetArray();
            m_writeNode->Resize(count);
            return true;
        }
        if (m_node->GetType() == ArchiveValueType::Array)
        {
            count = m_node->GetSize();
            return true;
        }
        return false;
    }

    size_t Archive::Size() const
    {
        return m_node ? m_node->GetSize() : 0;
    }

    bool Archive::TryRead(int64_t& v)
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

    bool Archive::TryRead(uint64_t& v)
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

    bool Archive::TryRead(double& v)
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

    bool Archive::TryRead(bool& v)
    {
        assert(IsReading());
        if (!IsReading())
        {
            return false;
        }
        if (m_node && m_node->TryGet(v)) return true;
        return false;
    }

    bool Archive::TryRead(std::string& v)
    {
        assert(IsReading());
        if (!IsReading())
        {
            return false;
        }
        if (m_node && m_node->TryGet(v)) return true;
        return false;
    }

    bool Archive::TryRead(index_string& v)
    {
        std::string text;
        if (!TryRead(text)) return false;
        v = index_string(std::move(text));
        return true;
    }

    void Archive::Write(int64_t v) { assert(IsWriting() && m_writeNode); if (IsWriting() && m_writeNode) m_writeNode->Set(v); }
    void Archive::Write(uint64_t v) { assert(IsWriting() && m_writeNode); if (IsWriting() && m_writeNode) m_writeNode->Set(v); }
    void Archive::Write(double v) { assert(IsWriting() && m_writeNode); if (IsWriting() && m_writeNode) m_writeNode->Set(v); }
    void Archive::Write(bool v) { assert(IsWriting() && m_writeNode); if (IsWriting() && m_writeNode) m_writeNode->Set(v); }
    void Archive::Write(std::string_view v) { assert(IsWriting() && m_writeNode); if (IsWriting() && m_writeNode) m_writeNode->Set(std::string(v)); }
    void Archive::Write(const std::string& v) { Write(std::string_view(v)); }
    void Archive::Write(const index_string& v) { Write(v.to_string()); }

    void Archive::WriteNull()
    {
        assert(IsWriting() && m_writeNode);
        if (IsWriting() && m_writeNode) m_writeNode->SetNull();
    }

    void Archive::ReadNull()
    {
        assert(IsReading());
    }

    std::vector<std::string> Archive::GetFieldNames() const
    {
        return m_node ? m_node->GetFieldNames() : std::vector<std::string>{};
    }
}
