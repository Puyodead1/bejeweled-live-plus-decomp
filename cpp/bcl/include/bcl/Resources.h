// System.Resources.ResourceManager over the tables compiled from the .resx files (bcl/ResourceTables.h).
#pragma once
#include "cs/Lang.h"

#include <unordered_map>

namespace System::Globalization { class CultureInfo; }
namespace System::Reflection { class Assembly; }
namespace bcl { struct ResourceTable; }

namespace System::Resources {

class ResourceManager : public virtual ::cs::Object
{
public:
    ResourceManager() {}
    ResourceManager(const ::cs::String& baseName, const ::cs::Ref<::System::Reflection::Assembly>& assembly);

    // The string for `name` in `culture` (the current UI culture when null), falling back to the culture's language
    // and then to the neutral resources; null when no table has it.
    virtual ::cs::String GetString(const ::cs::String& name, const ::cs::Ref<::System::Globalization::CultureInfo>& culture);

private:
    const ::bcl::ResourceTable* Find(const std::string& culture) const;

    std::string baseName_;
    std::unordered_map<std::string, const ::bcl::ResourceTable*> byCulture_;
    std::unordered_map<const char16_t*, ::cs::String> cache_;
};

}  // namespace System::Resources
