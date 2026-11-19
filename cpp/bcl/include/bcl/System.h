// Small System types: EventArgs, the service/async interfaces, Activator, AppContext, Console, Environment, GC,
// Uri, ValueType, IComparable, MarshalByRefObject and ComponentModel.Component.
#pragma once
#include "cs/Lang.h"

namespace System::IO { class TextWriter; }

namespace bcl {
// AppContext.BaseDirectory: set by the platform layer at startup (defaults to the working directory).
void SetBaseDirectory(const char* path);

// The full path of `relative` ('/'-separated) under the base directory, matching each name without regard to case:
// the game was made on a case-insensitive filesystem and asks for "en-US" or "badgesgrayicons" where the folders are
// "en-us" and "Badgesgrayicons". RomFS on Switch is case-sensitive. Returns an empty string when there is no match.
// Directory listings are cached, so the data must not change while the game runs. Thread-safe.
::cs::String ResolveDataPath(const ::cs::String& relative);
}  // namespace bcl

namespace System {

class EventArgs : public virtual ::cs::Object
{
public:
    EventArgs() {}
};

class IServiceProvider : public virtual ::cs::Object
{
public:
};

class IAsyncResult : public virtual ::cs::Object
{
public:
    virtual ::cs::Ref<::cs::Object> AsyncState() = 0;
};

class IComparable : public virtual ::cs::Object
{
public:
    virtual int32_t CompareTo(const ::cs::Ref<::cs::Object>& other) = 0;
};

class MarshalByRefObject : public virtual ::cs::Object
{
public:
    MarshalByRefObject() {}
};

class ValueType : public virtual ::cs::Object
{
public:
    ValueType() {}
};

class Activator : public virtual ::cs::Object
{
public:
    template <class T>
    static T CreateInstance()
    {
        if constexpr (::cs::detail::IsRefLike<T>::value)
            return ::cs::New<typename T::element_type>();
        else
            return T();
    }
};

class AppContext : public virtual ::cs::Object
{
public:
    // The directory holding the executable (and the Content folder), with a trailing separator.
    static ::cs::String BaseDirectory();
};

class Console : public virtual ::cs::Object
{
public:
    static ::cs::Ref<::System::IO::TextWriter> Error();
};

class Environment : public virtual ::cs::Object
{
public:
    static ::cs::String CurrentDirectory();
    static void SetCurrentDirectory(const ::cs::String& path);
    static ::cs::String GetEnvironmentVariable(const ::cs::String& name);
};

class GC : public virtual ::cs::Object
{
public:
    static void Collect() {}
    static void SuppressFinalize(const ::cs::Ref<::cs::Object>&) {}
};

class Uri : public virtual ::cs::Object
{
public:
    Uri() {}
    explicit Uri(const ::cs::String& s) : text_(s) {}
    ::cs::String ToString() override { return text_; }

private:
    ::cs::String text_;
};

}  // namespace System

namespace System::ComponentModel {

class Component : public ::System::MarshalByRefObject, public virtual ::cs::IDisposable
{
public:
    Component() {}
    void Dispose() override {}
};

}  // namespace System::ComponentModel
