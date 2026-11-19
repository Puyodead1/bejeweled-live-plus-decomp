#include "stubs/stubs.h"
#include "bcl/ResourceTables.h"

#include <cstring>

using ::cs::Ref;
using ::cs::String;

namespace System::Resources {

ResourceManager::ResourceManager(const String& baseName, const Ref<::System::Reflection::Assembly>&)
{
    if (baseName.IsNull()) ::cs::ThrowArgumentNull("baseName");
    baseName_ = baseName.ToUtf8();
    for (int i = 0; i < ::bcl::kResourceTableCount; i++)
    {
        const auto& t = ::bcl::kResourceTables[i];
        if (t.baseName && baseName_ == t.baseName) byCulture_[t.culture] = &t;
    }
}

const ::bcl::ResourceTable* ResourceManager::Find(const std::string& culture) const
{
    auto it = byCulture_.find(culture);
    return it == byCulture_.end() ? nullptr : it->second;
}

String ResourceManager::GetString(const String& name, const Ref<::System::Globalization::CultureInfo>& culture)
{
    if (name.IsNull()) ::cs::ThrowArgumentNull("name");
    auto c = culture ? culture : ::System::Globalization::CultureInfo::CurrentUICulture();
    std::string full = c->Name().ToUtf8();
    std::string lang = c->TwoLetterISOLanguageName().ToUtf8();
    std::string key = name.ToUtf8();
    const ::bcl::ResourceTable* tables[] = {Find(full), lang != full ? Find(lang) : nullptr, Find("")};
    for (const auto* t : tables)
    {
        if (!t) continue;
        int lo = 0, hi = t->count;
        while (lo < hi)
        {
            int mid = (lo + hi) / 2;
            int cmp = std::strcmp(t->strings[mid].key, key.c_str());
            if (cmp == 0)
            {
                const char16_t* v = t->strings[mid].value;
                auto [it, added] = cache_.try_emplace(v);
                if (added) it->second = String(v);
                return it->second;
            }
            if (cmp < 0) lo = mid + 1;
            else hi = mid;
        }
    }
    return String();
}

}  // namespace System::Resources
