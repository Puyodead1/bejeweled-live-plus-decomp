// C# runtime subset: object model.
//
// Every C# reference type derives (virtually) from cs::Object and is held through Ref<T>, an intrusive
// reference-counted pointer. Back-references that would form cycles use Ptr<T>, which doesn't own.
// Dereferencing a null Ref or Ptr throws NullReferenceException, as C# does.
//
// C# exceptions are thrown as Ref<Exception> (see Exceptions.h), so `catch (const Ref<Exception>&)` is the
// C# catch-all.
//
// Conventions the transpiler relies on:
//   - objects are created with cs::New<T>(args...);
//   - a class that holds Ref<> members of forward-declared types declares its destructor out of line;
//   - parameters of non-scalar type are passed as `const T&` (cs::In<T>).
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <utility>

namespace cs {

class Object;
class String;
template <class T> class Ref;
template <class T> class Ptr;

// Parameter passing: scalars by value, everything else by const reference.
template <class T>
using In = std::conditional_t<std::is_scalar_v<T>, T, const T&>;

[[noreturn]] void ThrowNullReference();
[[noreturn]] void ThrowInvalidCast();
[[noreturn]] void ThrowIndexOutOfRange();
[[noreturn]] void ThrowArgumentOutOfRange(const char* param);
[[noreturn]] void ThrowArgument(const char* message);
[[noreturn]] void ThrowArgumentNull(const char* param);
[[noreturn]] void ThrowInvalidOperation(const char* message);
[[noreturn]] void ThrowKeyNotFound();
[[noreturn]] void ThrowOverflow();
[[noreturn]] void ThrowDivideByZero();
[[noreturn]] void ThrowFormat(const char* message);
[[noreturn]] void ThrowNotSupported(const char* message);
[[noreturn]] void ThrowNotImplemented();

namespace detail {
struct AdoptTag {};
inline constexpr AdoptTag adopt{};
extern std::atomic<int64_t> liveObjects;
extern const bool trackObjects;  // BJ_TRACK_OBJECTS set: every live object is registered, for Object::WriteCensus
void TrackObject(Object* o, bool alive);
}  // namespace detail

class Object
{
public:
    // The count starts at 1 and New<T> adopts that reference. Taking Refs to `this` inside a constructor is
    // therefore safe: they can't drop the count to zero before construction finishes.
    Object() noexcept : refs_(1)
    {
        detail::liveObjects.fetch_add(1, std::memory_order_relaxed);
        if (detail::trackObjects) detail::TrackObject(this, true);
    }
    Object(const Object&) = delete;
    Object& operator=(const Object&) = delete;
    virtual ~Object();

    virtual String ToString();
    virtual bool Equals(const Ref<Object>& other);
    virtual int32_t GetHashCode();

    void AddRef() noexcept { refs_.fetch_add(1, std::memory_order_relaxed); }
    void Release() noexcept
    {
        if (refs_.fetch_sub(1, std::memory_order_acq_rel) != 1) return;
        // Park the count far from zero, so a Ref taken and dropped while the destructor runs (a keep-alive in a
        // method it calls, say) can't bring it back to zero and delete the object a second time.
        refs_.store(kDestroying, std::memory_order_relaxed);
        delete this;
    }
    int32_t RefCount() const noexcept { return refs_.load(std::memory_order_relaxed); }

    // Number of objects alive, for leak checks.
    static int64_t LiveObjects() noexcept { return detail::liveObjects.load(std::memory_order_relaxed); }
    // With BJ_TRACK_OBJECTS set, writes the live objects counted by type (most first) to the file at `path`; false
    // when tracking is off or the file can't be written.
    static bool WriteCensus(const char* path);

private:
    static constexpr int32_t kDestroying = INT32_MIN / 2;
    std::atomic<int32_t> refs_;
};

template <class T>
class Ref
{
    template <class U> friend class Ref;

public:
    using element_type = T;

    constexpr Ref() noexcept = default;
    constexpr Ref(std::nullptr_t) noexcept {}
    Ref(T* p) noexcept : p_(p) { if (p_) Obj(p_)->AddRef(); }
    Ref(T* p, detail::AdoptTag) noexcept : p_(p) {}
    Ref(const Ref& o) noexcept : Ref(o.p_) {}
    Ref(Ref&& o) noexcept : p_(std::exchange(o.p_, nullptr)) {}
    template <class U, std::enable_if_t<std::is_convertible_v<U*, T*>, int> = 0>
    Ref(const Ref<U>& o) noexcept : Ref(static_cast<T*>(o.p_)) {}
    template <class U, std::enable_if_t<std::is_convertible_v<U*, T*>, int> = 0>
    Ref(Ref<U>&& o) noexcept : p_(static_cast<T*>(std::exchange(o.p_, nullptr))) {}
    template <class U, std::enable_if_t<std::is_convertible_v<U*, T*>, int> = 0>
    Ref(const Ptr<U>& o) noexcept : Ref(static_cast<T*>(o.get())) {}
    ~Ref() { if (p_) Obj(p_)->Release(); }

    Ref& operator=(const Ref& o) noexcept { Ref(o).swap(*this); return *this; }
    Ref& operator=(Ref&& o) noexcept { Ref(std::move(o)).swap(*this); return *this; }
    Ref& operator=(std::nullptr_t) noexcept { Ref().swap(*this); return *this; }

    void swap(Ref& o) noexcept { std::swap(p_, o.p_); }

    T* get() const noexcept { return p_; }
    T* operator->() const
    {
        if (p_ == nullptr) ThrowNullReference();
        return p_;
    }
    T& operator*() const { return *operator->(); }
    explicit operator bool() const noexcept { return p_ != nullptr; }

    // Lets `array[i]`, `list[i]` and `dict[key]` work directly on references.
    template <class I>
    decltype(auto) operator[](I&& index) const { return (*operator->())[std::forward<I>(index)]; }

    // Iteration over the referenced collection (null throws, as foreach does in C#).
    auto begin() const { return operator->()->begin(); }
    auto end() const { return operator->()->end(); }

private:
    static Object* Obj(T* p) noexcept { return static_cast<Object*>(p); }
    T* p_ = nullptr;
};

// Non-owning reference: used for back-pointers listed in the transpiler's ownership table.
template <class T>
class Ptr
{
public:
    constexpr Ptr() noexcept = default;
    constexpr Ptr(std::nullptr_t) noexcept {}
    Ptr(T* p) noexcept : p_(p) {}
    template <class U, std::enable_if_t<std::is_convertible_v<U*, T*>, int> = 0>
    Ptr(const Ref<U>& r) noexcept : p_(r.get()) {}
    template <class U, std::enable_if_t<std::is_convertible_v<U*, T*>, int> = 0>
    Ptr(const Ptr<U>& r) noexcept : p_(r.get()) {}

    T* get() const noexcept { return p_; }
    T* operator->() const
    {
        if (p_ == nullptr) ThrowNullReference();
        return p_;
    }
    T& operator*() const { return *operator->(); }
    explicit operator bool() const noexcept { return p_ != nullptr; }
    template <class I>
    decltype(auto) operator[](I&& index) const { return (*operator->())[std::forward<I>(index)]; }
    auto begin() const { return operator->()->begin(); }
    auto end() const { return operator->()->end(); }

private:
    T* p_ = nullptr;
};

template <class T, class... Args>
Ref<T> New(Args&&... args)
{
    return Ref<T>(new T(std::forward<Args>(args)...), detail::adopt);
}

// A strong reference to `this` held for a whole method, as a running method keeps its object alive in C#. The
// transpiler emits it where a method may drop the last reference to its own object (tools/cs2cpp/KeepAlive.cs).
template <class T>
Ref<std::remove_const_t<T>> KeepAlive(T* self) noexcept
{
    return Ref<std::remove_const_t<T>>(const_cast<std::remove_const_t<T>*>(self));
}

namespace detail {
template <class T> struct IsRefLike : std::false_type {};
template <class T> struct IsRefLike<Ref<T>> : std::true_type {};
template <class T> struct IsRefLike<Ptr<T>> : std::true_type {};

inline const Object* Identity(std::nullptr_t) noexcept { return nullptr; }
template <class P>
const Object* Identity(const P& p) noexcept
{
    return p.get() ? static_cast<const Object*>(p.get()) : nullptr;
}
}  // namespace detail

// Reference equality (C# `==` on reference types without an overloaded operator).
template <class A, class B,
          std::enable_if_t<detail::IsRefLike<A>::value && detail::IsRefLike<B>::value, int> = 0>
bool operator==(const A& a, const B& b) noexcept { return detail::Identity(a) == detail::Identity(b); }
template <class A, class B,
          std::enable_if_t<detail::IsRefLike<A>::value && detail::IsRefLike<B>::value, int> = 0>
bool operator!=(const A& a, const B& b) noexcept { return !(a == b); }
template <class A, std::enable_if_t<detail::IsRefLike<A>::value, int> = 0>
bool operator==(const A& a, std::nullptr_t) noexcept { return a.get() == nullptr; }
template <class A, std::enable_if_t<detail::IsRefLike<A>::value, int> = 0>
bool operator!=(const A& a, std::nullptr_t) noexcept { return a.get() != nullptr; }

// `x as T`
template <class T, class P, std::enable_if_t<detail::IsRefLike<P>::value, int> = 0>
Ref<T> as(const P& p)
{
    return Ref<T>(dynamic_cast<T*>(p.get()));
}

// `x is T`
template <class T, class P, std::enable_if_t<detail::IsRefLike<P>::value, int> = 0>
bool is(const P& p)
{
    return dynamic_cast<T*>(p.get()) != nullptr;
}

// `(T)x` for reference types: null passes through, a wrong type throws InvalidCastException.
template <class T, class P, std::enable_if_t<detail::IsRefLike<P>::value, int> = 0>
Ref<T> cast(const P& p)
{
    if (p.get() == nullptr) return nullptr;
    T* t = dynamic_cast<T*>(p.get());
    if (t == nullptr) ThrowInvalidCast();
    return Ref<T>(t);
}

// Boxed value type.
template <class T>
class Box final : public virtual Object
{
public:
    explicit Box(T v) : Value(std::move(v)) {}
    // A boxed value prints, compares and hashes as the value does in C#. Defined in String.h, after ToStr.
    String ToString() override;
    bool Equals(const Ref<Object>& other) override;
    int32_t GetHashCode() override;
    T Value;
};

template <class T>
Ref<Object> box(T v)
{
    return New<Box<T>>(std::move(v));
}

// `(T)obj` where T is a value type.
template <class T>
T unbox(const Ref<Object>& o)
{
    if (!o) ThrowNullReference();
    auto* b = dynamic_cast<Box<T>*>(o.get());
    if (b == nullptr) ThrowInvalidCast();
    return b->Value;
}

// object.ReferenceEquals
template <class A, class B>
bool ReferenceEquals(const A& a, const B& b) noexcept { return detail::Identity(a) == detail::Identity(b); }

// System.IDisposable
class IDisposable : public virtual Object
{
public:
    virtual void Dispose() = 0;
};

// `lock (obj) { ... }` takes a recursive mutex picked by the object's address.
class LockGuard
{
public:
    explicit LockGuard(const void* target);
    ~LockGuard();
    LockGuard(const LockGuard&) = delete;
    LockGuard& operator=(const LockGuard&) = delete;

private:
    void* mutex_;
};

}  // namespace cs
