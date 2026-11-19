// System.Globalization subset: culture names only (formatting is invariant, see cs::Format).
// Included by cpp/generated/stubs/stubs.h (see tools/cs2cpp/provided.json).
#pragma once
#include "cs/Lang.h"

namespace bcl {
// The culture the platform reports (e.g. "de-DE"); read once, the first time a current culture is needed.
// BJ_LANG in the environment overrides it on desktop. Defaults to "en-US".
void SetSystemCultureName(const char* name);
}  // namespace bcl

namespace System::Globalization {

class CultureInfo : public virtual ::cs::Object
{
public:
    explicit CultureInfo(::cs::String name);

    static ::cs::Ref<CultureInfo> CurrentCulture();
    static void SetCurrentCulture(const ::cs::Ref<CultureInfo>& value);
    static ::cs::Ref<CultureInfo> CurrentUICulture();
    static void SetCurrentUICulture(const ::cs::Ref<CultureInfo>& value);
    static ::cs::Ref<CultureInfo> DefaultThreadCurrentCulture();
    static void SetDefaultThreadCurrentCulture(const ::cs::Ref<CultureInfo>& value);
    static ::cs::Ref<CultureInfo> DefaultThreadCurrentUICulture();
    static void SetDefaultThreadCurrentUICulture(const ::cs::Ref<CultureInfo>& value);
    // Accepts any well-formed name ("de", "de-DE"); throws CultureNotFoundException otherwise.
    static ::cs::Ref<CultureInfo> GetCultureInfo(const ::cs::String& name);

    virtual ::cs::String Name();
    virtual ::cs::String TwoLetterISOLanguageName();
    ::cs::String ToString() override { return name_; }

private:
    ::cs::String name_;
};

class CultureNotFoundException : public ::cs::ArgumentException
{
public:
    CultureNotFoundException() {}
};

}  // namespace System::Globalization
