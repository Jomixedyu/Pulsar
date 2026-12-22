#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace jxcorlib::ser
{
    enum class ValueType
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

    class Value
    {
    public:
        Value();
        Value(const Value&) = delete;
        Value& operator=(const Value&) = delete;
        Value(Value&&) noexcept = default;
        Value& operator=(Value&&) noexcept = default;
        ~Value();

        std::unique_ptr<Value> Clone() const;
        bool Equals(const Value& other) const;
        void Assign(const Value& other);

        ValueType GetType() const;
        bool IsNull() const { return GetType() == ValueType::Null; }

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

        const Value* FindField(std::string_view name) const;
        Value* FindField(std::string_view name);
        Value& AddField(std::string_view name);
        bool RemoveField(std::string_view name);
        std::vector<std::string> GetFieldNames() const;

        size_t GetSize() const;
        const Value* At(size_t index) const;
        Value* At(size_t index);
        void Resize(size_t size);

    private:
        using ObjectStorage = std::vector<std::pair<std::string, std::unique_ptr<Value>>>;
        using ArrayStorage = std::vector<std::unique_ptr<Value>>;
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
