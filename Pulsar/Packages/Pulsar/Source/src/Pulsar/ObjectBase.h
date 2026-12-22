#pragma once

#include <CoreLib/List.h>
#include <cstdint>
#include <string>
#include <memory>
#include <cassert>
#include <CoreLib/CommonException.h>
#include <CoreLib/Events.hpp>
#include <CoreLib/Guid.h>
#include <Pulsar/EngineMath.h>
#include <unordered_map>

namespace jxcorlib::ser { class NodeAccessor; }
#include <unordered_set>
#include <CoreLib/IndexString.h>
#include <CoreLib/sser.hpp>
#include "Assembly.h"
#include <CoreLib.Serialization/NodeAccessor.h>

#define WITH_EDITOR

#define DECL_PTR(Class) \
CORELIB_DECL_SHORTSPTR(Class); \
using Class##_ref = ::pulsar::ObjectPtr<Class>;


#define assert_err(expr, msg)
#define assert_warn(expr, msg)

namespace pulsar
{
    class Asset;
    class SerializeContext;
    class ObjectBase;
    template<typename T, bool Strong> class BasicObjectPtr;
    template<typename T> using ObjectPtr = BasicObjectPtr<T, false>;
    template<typename T> using RCPtr = BasicObjectPtr<T, true>;
    using AssetLocalId = uint64_t;

    struct ObjectHandle
    {
        uint64_t value = 0;
        ObjectHandle() = default;


        static ObjectHandle parse(const std::string& str)
        {
            ObjectHandle h;
            h.value = std::stoull(str);
            return h;
        }
        std::string to_string() const
        {
            return std::to_string(value);
        }
        bool operator==(const ObjectHandle& other) const
        {
            return value == other.value;
        }
        bool is_empty() const
        {
            return value == 0ull;
        }
        operator bool() const
        {
            return value != 0ull;
        }
    };

    class BoxingObjectHandle : public BoxingObject, public IStringify
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::BoxingObjectHandle, BoxingObject);
        CORELIB_IMPL_INTERFACES(IStringify)
    public:
        using unboxing_type = ObjectHandle;
        ObjectHandle get_unboxing_value() { return ptr; }
        BoxingObjectHandle() : CORELIB_INIT_INTERFACE(IStringify) {}
        explicit BoxingObjectHandle(const ObjectHandle& invalue) : ptr(invalue),
                                                                     CORELIB_INIT_INTERFACE(IStringify) {}

        void IStringify_Parse(const string& value) override
        {
            ptr = ObjectHandle::parse(value);
        }

        string IStringify_Stringify() override
        {
            return ptr.to_string();
        }

        [[always_inline]] ObjectHandle GetHandle() const noexcept
        {
            return ptr;
        }
        [[always_inline]] void SetHandle(const ObjectHandle& handle) noexcept
        {
            ptr = handle;
        }

        ObjectHandle ptr;
    };
    //    using ObjectHandle = guid_t;
}
CORELIB_DECL_BOXING(pulsar::ObjectHandle, pulsar::BoxingObjectHandle);


namespace std
{
    template<>
    struct hash<pulsar::ObjectHandle>
    {
        size_t operator()(const pulsar::ObjectHandle& ptr) const noexcept
        {
            return std::hash<uint64_t>()(ptr.value);
        }
    };
}

namespace pulsar
{
    class EngineException : public ExceptionBase
    {
    public:
        virtual const char* name() const override { return "EngineException"; }
        using ExceptionBase::ExceptionBase;
    };



    template<typename K, typename V>
    using hash_map = std::unordered_map<K, V>;

    template<typename T>
    using hash_set = std::unordered_set<T>;

    using ObjectFlags = uint64_t;
    enum ObjectFlags_ : uint64_t
    {
        OF_NoFlag           = 0,
        OF_Transient        = 1 << 1,
        OF_Instantiable     = 1 << 2,
        OF_HideInHierarchy  = 1 << 3,
        OF_Preview          = 1 << 5,
        OF_Destroying       = 1 << 6,
    };

    enum class DependencyObjectState
    {
        Unload = 0x01,
        Modified = 0x02,
    };
    ENUM_CLASS_FLAGS(DependencyObjectState);

    class AssetIconAttribute : public Attribute
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::AssetIconAttribute, Attribute);
    public:
        explicit AssetIconAttribute(const char* iconPath) : m_iconPath(iconPath){}
        const char* GetIconPath() const { return m_iconPath; }
    private:
        const char* m_iconPath;
    };

    class ObjectBase : public Object
    {
        friend class RuntimeObjectManager;
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::ObjectBase, Object);
        CORELIB_CLASS_ATTR(new AssetIconAttribute("PulsarEd/Icons/object.png"))
    public:
        ObjectBase();
        ~ObjectBase() noexcept override = default;
    public:
        [[always_inline]] ObjectHandle GetObjectHandle() const noexcept { return this->m_objectHandle; }
    public:
        virtual void PostEditChange(FieldInfo* info);

        // Symmetric serialization: the default walks reflection-declared fields;
        // override for binary blobs, references, or version migration.
        virtual void Serialize(SerializeContext& context);
        virtual void CollectObjectReferences(array_list<ObjectHandle>& references) const;
        virtual void PostLoad() {}
        guid_t GetAssetGuid() const noexcept;
    public:
        index_string GetIndexName() const noexcept { return m_name; }
        void         SetIndexName(index_string name) noexcept;
        string       GetName() const noexcept { return m_name.to_string(); }
        void         SetName(string_view name) noexcept;
        ObjectFlags  GetObjectFlags() const noexcept { return m_flags; }
        bool         HasObjectFlags(ObjectFlags flags) const noexcept { return m_flags & flags;}
        bool         IsPersistent() const noexcept;

        virtual void OnNotifyObserver(ObjectHandle inDependency, DependencyObjectState msg);

        virtual void GetSubscribeObserverHandles(array_list<ObjectHandle>& out) {}
        void RebuildObserver();
    protected:
        void SetObjectFlags(ObjectFlags flags) noexcept { m_flags = flags; }
        virtual void OnDestroy();
        void SendOuterDependencyMsg(DependencyObjectState msg) const;

        index_string m_name;         // 8
        ObjectFlags  m_flags{};      // 8
    private:
        ObjectHandle m_objectHandle; // 8
    };

    inline constexpr int kSizeObjectBase = sizeof(ObjectBase);

    struct ManagedPointer
    {
        friend class RuntimeObjectManager;

        ObjectBase* Pointer{};
        ObjectHandle Handle{};
        [[always_inline]] ObjectBase* Get() const
        {
            return Pointer;
        }
        void SetEmptyPtr()
        {
            Pointer = nullptr;
        }
    private:
        template<bool> friend class BasicObjectPtrBase;
        size_t m_strongCount = 0;
        void AddStrong() noexcept { ++m_strongCount; }
        void ReleaseStrong() noexcept;
    };

    struct RuntimeObjectInfo
    {
        ObjectHandle Handle;
        ObjectBase* Pointer{};
        int ManagedCounter{};
        size_t StrongCounter{};
    };

    class RuntimeObjectManager final
    {
    public:
        static ObjectBase* GetObject(const ObjectHandle& id) noexcept;
        static SPtr<ObjectBase> GetSharedObject(const ObjectHandle& id) noexcept;
        static SPtr<ManagedPointer> GetPointer(const ObjectHandle& id) noexcept;
        static bool IsValid(const ObjectHandle& id) noexcept;
        static bool DestroyObject(ObjectHandle id) noexcept;
        static void GetData(size_t* total, size_t* place, size_t* alive);
        static void Terminate();
        static void TickGCollect();
        static void ForEachObject(const std::function<void(const RuntimeObjectInfo&)>& func);

        //<id, type, is_create>
        static Action<ObjectHandle, Type*, bool> ObjectHook;
        static Action<ObjectBase*> OnPostEditChanged;

        static void NotifyDependencySource(ObjectHandle dest, DependencyObjectState id);
        static void RebuildMessageBox(ObjectBase* obj);
    private:
        friend RCPtr<ObjectBase> NewObject(Type* type, ObjectFlags flags);
        static void RegisterObject(const SPtr<ObjectBase>& object, ObjectFlags flags);
    };

    class InlineObjectAttribute : public Attribute
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::InlineObjectAttribute, Attribute);
    };

    template<bool Strong>
    class BasicObjectPtrBase
    {
    public:
        BasicObjectPtrBase() = default;
        BasicObjectPtrBase(std::nullptr_t) noexcept {}
        explicit BasicObjectPtrBase(ObjectHandle handle) noexcept : BasicObjectPtrBase(RuntimeObjectManager::GetPointer(handle)) {}
        BasicObjectPtrBase(const BasicObjectPtrBase& other) noexcept : BasicObjectPtrBase(other.m_pointer) {}
        BasicObjectPtrBase(BasicObjectPtrBase&&) noexcept = default;
        ~BasicObjectPtrBase()
        {
            if constexpr (Strong)
                if (m_pointer) m_pointer->ReleaseStrong();
        }
        BasicObjectPtrBase& operator=(BasicObjectPtrBase other) noexcept
        {
            m_pointer.swap(other.m_pointer);
            return *this;
        }
        void Reset() noexcept { *this = nullptr; }
        static BasicObjectPtrBase FromHandle(ObjectHandle handle) noexcept { return BasicObjectPtrBase(handle); }
        BasicObjectPtrBase<false> Weak() const noexcept requires Strong
        {
            return BasicObjectPtrBase<false>(m_pointer);
        }
        BasicObjectPtrBase<true> Lock() const noexcept requires (!Strong)
        {
            auto* object = GetObjectPointer();
            if (!object || object->HasObjectFlags(OF_Destroying)) return {};
            return BasicObjectPtrBase<true>(m_pointer);
        }
        ObjectHandle GetHandle() const noexcept { return m_pointer ? m_pointer->Handle : ObjectHandle{}; }
        ObjectBase* GetObjectPointer() const noexcept { return m_pointer ? m_pointer->Get() : nullptr; }
        ObjectBase* operator->() const noexcept { return GetObjectPointer(); }
        bool IsEmpty() const noexcept { return !m_pointer; }
        bool IsMissing() const noexcept { return !IsEmpty() && !IsValid(); }
        bool IsValid() const noexcept { return GetObjectPointer() != nullptr; }
        operator bool() const noexcept { return IsValid(); }
        bool operator==(std::nullptr_t) const noexcept { return !IsValid(); }
        template<bool OtherStrong>
        bool operator==(const BasicObjectPtrBase<OtherStrong>& other) const noexcept { return GetHandle() == other.GetHandle(); }

    private:
        template<bool> friend class BasicObjectPtrBase;
        explicit BasicObjectPtrBase(SPtr<ManagedPointer> pointer) noexcept : m_pointer(std::move(pointer))
        {
            if constexpr (Strong)
                if (m_pointer) m_pointer->AddStrong();
        }
        SPtr<ManagedPointer> m_pointer;
    };

    using ObjectPtrBase = BasicObjectPtrBase<false>;
    using RCPtrBase = BasicObjectPtrBase<true>;

    template<typename T>
    concept baseof_objectbase = std::is_base_of<ObjectBase, T>::value;

    template<typename T, bool Strong>
    class BasicObjectPtr : public BasicObjectPtrBase<Strong>
    {
        using Base = BasicObjectPtrBase<Strong>;
    public:
        using element_type = T;

        BasicObjectPtr() = default;
        BasicObjectPtr(std::nullptr_t) noexcept {}
        BasicObjectPtr(Base reference) noexcept : Base(std::move(reference)) {}
        template<typename U> requires std::is_base_of_v<T, U>
        BasicObjectPtr(const BasicObjectPtr<U, Strong>& other) noexcept : Base(other) {}

        static BasicObjectPtr FromHandle(ObjectHandle handle) noexcept { return Base::FromHandle(handle); }
        ObjectPtr<T> Weak() const noexcept requires Strong { return Base::Weak(); }
        RCPtr<T> Lock() const noexcept requires (!Strong) { return Base::Lock(); }
        T* GetPtr() const noexcept { return dynamic_cast<T*>(this->GetObjectPointer()); }
        bool IsValid() const noexcept { return GetPtr() != nullptr; }
        bool IsMissing() const noexcept { return !this->IsEmpty() && !IsValid(); }
        operator bool() const noexcept { return IsValid(); }
        T* operator->() const
        {
            auto* pointer = GetPtr();
            if (!pointer) throw NullPointerException();
            return pointer;
        }
    };

    template<typename Pointer>
    class BasicBoxingObjectPtr : public PointerBoxingObject, public IStringify
    {
        CORELIB_DEF_TEMPLATE_TYPE(AssemblyObject_pulsar, pulsar::BasicBoxingObjectPtr, PointerBoxingObject, Pointer);
        CORELIB_IMPL_INTERFACES(IStringify)
    public:
        using unboxing_type = Pointer;
        Pointer get_unboxing_value() const { return ptr; }
        BasicBoxingObjectPtr() : CORELIB_INIT_INTERFACE(IStringify) {}
        explicit BasicBoxingObjectPtr(const Pointer& value) : ptr(value), CORELIB_INIT_INTERFACE(IStringify) {}
        Object* GetPointer() const override { return ptr.GetObjectPointer(); }
        void SetPointer(Object* object) override;
        void IStringify_Parse(const string& value) override;
        string IStringify_Stringify() override;
        ObjectHandle GetHandle() const noexcept { return ptr.GetHandle(); }
        void SetHandle(ObjectHandle handle) noexcept { ptr = Pointer::FromHandle(handle); }
        Pointer ptr;
    };

    using BoxingObjectPtrBase = BasicBoxingObjectPtr<ObjectPtrBase>;
    using BoxingRCPtrBase = BasicBoxingObjectPtr<RCPtrBase>;
}
CORELIB_DECL_BOXING(pulsar::ObjectPtrBase, pulsar::BoxingObjectPtrBase);
CORELIB_DECL_BOXING(pulsar::RCPtrBase, pulsar::BoxingRCPtrBase);

namespace pulsar
{
    template<typename T, bool Strong>
    BasicObjectPtr<T, Strong> cast(const BasicObjectPtrBase<Strong>& object)
    {
        if (object.IsMissing() || dynamic_cast<T*>(object.GetObjectPointer())) return object;
        return {};
    }

    void ReadWriteValue(ser::NodeAccessor archive, ObjectPtrBase& value);
    void ReadWriteValue(ser::NodeAccessor archive, RCPtrBase& value);

    template<typename T, bool Strong>
    void ReadWriteValue(ser::NodeAccessor archive, BasicObjectPtr<T, Strong>& value)
    {
        BasicObjectPtrBase<Strong> reference = value;
        ReadWriteValue(archive, reference);
        if (archive.IsReading() && !archive.HasError()) value = cast<T>(reference);
    }

    RCPtr<ObjectBase> NewObject(Type* type, ObjectFlags flags = OF_NoFlag);
    template<baseof_objectbase T>
    RCPtr<T> NewObject(ObjectFlags flags = OF_NoFlag) { return cast<T>(NewObject(cltypeof<T>(), flags)); }


    template<bool Strong>
    void DestroyObject(const BasicObjectPtrBase<Strong>& object) noexcept
    {
        RuntimeObjectManager::DestroyObject(object.GetHandle());
    }

}

#define DECL_OBJECTPTR_SELF        \
    ObjectPtr<ThisClass> self_ptr() const \
    { \
        return ObjectPtr<ThisClass>::FromHandle(GetObjectHandle()); \
    }

namespace jxcorlib
{
    template<typename T, bool Strong>
    struct type_redirect<pulsar::BasicObjectPtr<T, Strong>>
    {
        using type = pulsar::BasicObjectPtrBase<Strong>;
    };

    template<typename T, bool Strong>
    struct type_wrapper<pulsar::BasicObjectPtr<T, Strong>>
    {
        using type = T;
    };

}

namespace pulsar
{
    DECL_PTR(ObjectBase);
}

namespace std
{
    template<bool Strong>
    struct hash<pulsar::BasicObjectPtrBase<Strong>>
    {
        size_t operator()(const pulsar::BasicObjectPtrBase<Strong>& ptr) const noexcept
        {
            return std::hash<pulsar::ObjectHandle>()(ptr.GetHandle());
        }
    };

    template<typename T, bool Strong>
    struct hash<pulsar::BasicObjectPtr<T, Strong>>
    {
        size_t operator()(const pulsar::BasicObjectPtr<T, Strong>& ptr) const noexcept
        {
            return std::hash<pulsar::ObjectHandle>()(ptr.GetHandle());
        }
    };

}
