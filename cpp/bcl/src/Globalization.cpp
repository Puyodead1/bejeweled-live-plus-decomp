#include "stubs/stubs.h"

#include <cstdlib>
#include <string>

using ::cs::Ref;
using ::cs::String;
using ::System::Globalization::CultureInfo;

namespace {

std::string& SystemName()
{
    static std::string name = [] {
        if (const char* env = std::getenv("BJ_LANG"); env && *env) return std::string(env);
        return std::string("en-US");
    }();
    return name;
}

bool WellFormed(const std::u16string& s)
{
    // language[-region...]: letters, digits and '-', starting with 2-3 letters
    if (s.size() < 2) return false;
    size_t i = 0;
    while (i < s.size() && ((s[i] >= u'a' && s[i] <= u'z') || (s[i] >= u'A' && s[i] <= u'Z'))) i++;
    if (i < 2 || i > 3) return false;
    for (; i < s.size(); i++)
    {
        char16_t c = s[i];
        bool ok = (c >= u'a' && c <= u'z') || (c >= u'A' && c <= u'Z') || (c >= u'0' && c <= u'9') || c == u'-' || c == u'_';
        if (!ok) return false;
    }
    return true;
}

struct Current
{
    Ref<CultureInfo> culture, uiCulture, defaultCulture, defaultUiCulture;
};

Current& State()
{
    static Current s;
    return s;
}

Ref<CultureInfo> SystemCulture()
{
    static Ref<CultureInfo> c = ::cs::New<CultureInfo>(String::FromUtf8(SystemName()));
    return c;
}

}  // namespace

namespace bcl {
void SetSystemCultureName(const char* name)
{
    if (name && *name && !std::getenv("BJ_LANG")) SystemName() = name;
}
}  // namespace bcl

namespace System::Globalization {

CultureInfo::CultureInfo(String name)
{
    std::u16string v = name.Value();
    for (auto& c : v)
        if (c == u'_') c = u'-';
    name_ = String(std::move(v));
}

Ref<CultureInfo> CultureInfo::CurrentCulture()
{
    auto& s = State();
    if (!s.culture) s.culture = s.defaultCulture ? s.defaultCulture : SystemCulture();
    return s.culture;
}
void CultureInfo::SetCurrentCulture(const Ref<CultureInfo>& value)
{
    if (!value) ::cs::ThrowArgumentNull("value");
    State().culture = value;
}
Ref<CultureInfo> CultureInfo::CurrentUICulture()
{
    auto& s = State();
    if (!s.uiCulture) s.uiCulture = s.defaultUiCulture ? s.defaultUiCulture : SystemCulture();
    return s.uiCulture;
}
void CultureInfo::SetCurrentUICulture(const Ref<CultureInfo>& value)
{
    if (!value) ::cs::ThrowArgumentNull("value");
    State().uiCulture = value;
}
Ref<CultureInfo> CultureInfo::DefaultThreadCurrentCulture() { return State().defaultCulture; }
void CultureInfo::SetDefaultThreadCurrentCulture(const Ref<CultureInfo>& value) { State().defaultCulture = value; }
Ref<CultureInfo> CultureInfo::DefaultThreadCurrentUICulture() { return State().defaultUiCulture; }
void CultureInfo::SetDefaultThreadCurrentUICulture(const Ref<CultureInfo>& value) { State().defaultUiCulture = value; }

Ref<CultureInfo> CultureInfo::GetCultureInfo(const String& name)
{
    if (name.IsNull()) ::cs::ThrowArgumentNull("name");
    if (!WellFormed(name.Value())) ::cs::Throw(::cs::New<CultureNotFoundException>());
    return ::cs::New<CultureInfo>(name);
}

String CultureInfo::Name() { return name_; }

String CultureInfo::TwoLetterISOLanguageName()
{
    const std::u16string& v = name_.Value();
    size_t dash = v.find(u'-');
    std::u16string lang = v.substr(0, dash == std::u16string::npos ? v.size() : dash);
    for (auto& c : lang)
        if (c >= u'A' && c <= u'Z') c = char16_t(c - u'A' + u'a');
    return String(std::move(lang));
}

}  // namespace System::Globalization
