#include "cs/Core.h"
#include "cs/Exceptions.h"
#include "cs/StaticInit.h"
#include "cs/String.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string_view>
#include <typeinfo>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#if defined(__GNUC__)
#include <cxxabi.h>
#endif

namespace cs {

namespace detail {
std::atomic<int64_t> liveObjects{0};
const bool trackObjects = [] {
    const char* e = std::getenv("BJ_TRACK_OBJECTS");
    return e != nullptr && *e != 0 && *e != '0';
}();

namespace {
std::mutex& TrackedMutex()
{
    static std::mutex* m = new std::mutex;  // never destroyed: objects outlive static destruction
    return *m;
}
std::unordered_set<Object*>& Tracked()
{
    static auto* s = new std::unordered_set<Object*>;
    return *s;
}
}  // namespace

void TrackObject(Object* o, bool alive)
{
    std::lock_guard<std::mutex> lock(TrackedMutex());
    if (alive) Tracked().insert(o);
    else Tracked().erase(o);
}
}  // namespace detail

Object::~Object()
{
    detail::liveObjects.fetch_sub(1, std::memory_order_relaxed);
    if (detail::trackObjects) detail::TrackObject(this, false);
}

bool Object::WriteCensus(const char* path)
{
    if (!detail::trackObjects) return false;
    std::unordered_map<std::string_view, int64_t> counts;
    {
        std::lock_guard<std::mutex> lock(detail::TrackedMutex());
        for (Object* o : detail::Tracked()) counts[typeid(*o).name()]++;
    }
    std::vector<std::pair<std::string_view, int64_t>> rows(counts.begin(), counts.end());
    std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    std::FILE* f = std::fopen(path, "wb");
    if (f == nullptr) return false;
    for (const auto& [name, n] : rows) std::fprintf(f, "%lld %.*s\n", static_cast<long long>(n), static_cast<int>(name.size()), name.data());
    std::fclose(f);
    return true;
}

String Object::ToString()
{
    // C# prints the full type name; the demangled C++ name ("cs::IOException") is the closest equivalent.
    const char* raw = typeid(*this).name();
#if defined(__GNUC__)
    int status = 0;
    char* demangled = abi::__cxa_demangle(raw, nullptr, nullptr, &status);
    if (status == 0 && demangled != nullptr)
    {
        String name = String::FromLatin1(demangled);
        std::free(demangled);
        return name;
    }
    return String::FromLatin1(raw);
#else
    std::string_view name(raw);
    for (std::string_view prefix : {"class ", "struct "})
        if (name.substr(0, prefix.size()) == prefix) name.remove_prefix(prefix.size());
    return String::FromLatin1(name);
#endif
}

bool Object::Equals(const Ref<Object>& other) { return other.get() == this; }

int32_t Object::GetHashCode()
{
    auto v = reinterpret_cast<uintptr_t>(this);
    return int32_t(uint32_t(v >> 4) ^ uint32_t(uint64_t(v) >> 32));
}

// ---- exceptions -------------------------------------------------------------------------------------------

void RunCctor(std::atomic<int>& state, void (*cctor)())
{
    static std::recursive_mutex mutex;
    std::lock_guard lock(mutex);
    if (state.load(std::memory_order_relaxed) != 0) return;  // done, or running further up this thread's stack
    state.store(1, std::memory_order_relaxed);
    struct Done
    {
        std::atomic<int>& s;
        ~Done() { s.store(2, std::memory_order_release); }  // a throwing initialiser is not retried, as in .NET
    } done{state};
    cctor();
}

namespace detail { void TraceThrow(const Ref<Exception>& ex); }

void Throw(const Ref<Exception>& ex)
{
    if (!ex) Throw(New<NullReferenceException>());
    detail::TraceThrow(ex);
    throw ex;
}

namespace {
String Param(const char* name) { return String::FromLatin1(name ? name : ""); }
}  // namespace

void ThrowNullReference() { Throw(New<NullReferenceException>()); }
void ThrowInvalidCast() { Throw(New<InvalidCastException>()); }
void ThrowIndexOutOfRange() { Throw(New<IndexOutOfRangeException>()); }
void ThrowArgumentOutOfRange(const char* param)
{
    Throw(New<ArgumentOutOfRangeException>(
        String::Concat(String(u"Specified argument was out of the range of valid values. (Parameter '"), Param(param),
                       String(u"')"))));
}
void ThrowArgument(const char* message) { Throw(New<ArgumentException>(Param(message))); }
void ThrowArgumentNull(const char* param)
{
    Throw(New<ArgumentNullException>(
        String::Concat(String(u"Value cannot be null. (Parameter '"), Param(param), String(u"')"))));
}
void ThrowInvalidOperation(const char* message) { Throw(New<InvalidOperationException>(Param(message))); }
void ThrowKeyNotFound() { Throw(New<KeyNotFoundException>()); }
void ThrowOverflow() { Throw(New<OverflowException>()); }
void ThrowDivideByZero() { Throw(New<DivideByZeroException>()); }
void ThrowFormat(const char* message) { Throw(New<FormatException>(Param(message))); }
void ThrowNotSupported(const char* message) { Throw(New<NotSupportedException>(Param(message))); }
void ThrowNotImplemented() { Throw(New<NotImplementedException>()); }
void Unsupported(const char* what)
{
    Throw(New<NotImplementedException>(String::FromUtf8(std::string("cs2cpp: unsupported construct: ") + what)));
}

String Exception::Message()
{
    if (message_.IsNull()) return String(DefaultMessage());
    return message_;
}

String Exception::ToString()
{
    String s = Concat(Object::ToString(), String(u": "), Message());
    if (inner_) s = Concat(s, String(u" ---> "), inner_->ToString());
    return s;
}

// ---- lock -------------------------------------------------------------------------------------------------

namespace {
constexpr size_t kStripes = 64;
std::recursive_mutex& Stripe(const void* p)
{
    static std::recursive_mutex stripes[kStripes];
    auto v = reinterpret_cast<uintptr_t>(p);
    return stripes[(v >> 4) % kStripes];
}
}  // namespace

LockGuard::LockGuard(const void* target)
{
    if (target == nullptr) ThrowArgumentNull("obj");
    auto& m = Stripe(target);
    m.lock();
    mutex_ = &m;
}

LockGuard::~LockGuard() { static_cast<std::recursive_mutex*>(mutex_)->unlock(); }

}  // namespace cs
