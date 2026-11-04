#pragma once
#include <CoreLib/Guid.h>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace jxcorlib::ser
{
    using BlobId = guid_t;

    struct ArchiveBlobHandle
    {
        BlobId Id;
        uint64_t Offset = 0;
        uint64_t Size = 0;

        bool IsEmpty() const { return Id.is_empty() || Size == 0; }
    };

    enum class ArchiveValueType
    {
        Invalid,
        Null,
        Int,
        Unsigned,
        Double,
        Bool,
        String,
        Object,
        Array,
    };

    class ArchiveValue
    {
    public:
        ArchiveValue();
        ArchiveValue(const ArchiveValue&) = delete;
        ArchiveValue& operator=(const ArchiveValue&) = delete;
        ArchiveValue(ArchiveValue&&) noexcept = default;
        ArchiveValue& operator=(ArchiveValue&&) noexcept = default;
        ~ArchiveValue();

        std::unique_ptr<ArchiveValue> Clone() const;
        bool Equals(const ArchiveValue& other) const;
        void Assign(const ArchiveValue& other);

        ArchiveValueType GetType() const;
        bool IsNull() const { return GetType() == ArchiveValueType::Null; }

        void SetNull();
        void Set(int64_t value);
        void Set(uint64_t value);
        void Set(double value);
        void Set(bool value);
        void Set(std::string value);
        void SetObject();
        void SetArray();

        bool TryGet(int64_t& value) const;
        bool TryGet(uint64_t& value) const;
        bool TryGet(double& value) const;
        bool TryGet(bool& value) const;
        bool TryGet(std::string& value) const;

        const ArchiveValue* FindField(std::string_view name) const;
        ArchiveValue* FindField(std::string_view name);
        ArchiveValue* CreateField(std::string_view name);
        bool RemoveField(std::string_view name);
        std::vector<std::string> GetFieldNames() const;

        size_t GetSize() const;
        const ArchiveValue* At(size_t index) const;
        ArchiveValue* At(size_t index);
        void Resize(size_t size);

    private:
        using ObjectStorage = std::vector<std::pair<std::string, std::unique_ptr<ArchiveValue>>>;
        using ArrayStorage = std::vector<std::unique_ptr<ArchiveValue>>;
        using Storage = std::variant<
            std::nullptr_t,
            int64_t,
            uint64_t,
            double,
            bool,
            std::string,
            ObjectStorage,
            ArrayStorage>;
        Storage m_value;
    };
}
