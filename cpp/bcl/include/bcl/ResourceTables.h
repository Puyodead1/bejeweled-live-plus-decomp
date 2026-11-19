// String resources compiled from the .resx files (cpp/generated/tables/resources.cpp, written by tools/cs2cpp).
#pragma once

namespace bcl {

struct ResourceString
{
    const char* key;
    const char16_t* value;
};

struct ResourceTable
{
    const char* baseName;  // e.g. "BejeweledLivePlus.Localization.Strings"
    const char* culture;   // "" for the neutral resources, otherwise e.g. "de"
    const ResourceString* strings;  // sorted by key (ordinal)
    int count;
};

extern const ResourceTable kResourceTables[];
extern const int kResourceTableCount;

}  // namespace bcl
