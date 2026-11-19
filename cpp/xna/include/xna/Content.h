// Microsoft.Xna.Framework.Content: ContentManager over uncompressed XNB files (WP7 platform 'm', version 5),
// ContentReader and the type-reader registry. Readers are found by the type name the XNB names (the part before
// the first comma); the XNA ones are built in, the game registers its own (ResourceXmlReader) at start-up.
// Included by cpp/generated/stubs/stubs.h (see tools/cs2cpp/provided.json).
#pragma once
#include "cs/Lang.h"
#include "cs/IO.h"
#include "bcl/System.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace Microsoft::Xna::Framework::Content {

class ContentManager;
class ContentTypeReader;

class ContentLoadException : public ::cs::Exception
{
public:
    explicit ContentLoadException(::cs::String message) : ::cs::Exception(std::move(message)) {}
};

class ContentReader : public ::cs::BinaryReader
{
public:
    ContentReader() : ::cs::BinaryReader(::cs::Ref<::cs::Stream>()) {}
    ContentReader(const ::cs::Ref<::cs::Stream>& stream, ContentManager* manager, const ::cs::String& assetName)
        : ::cs::BinaryReader(stream), manager_(manager), assetName_(assetName)
    {
    }
    void Dispose() override { ::cs::BinaryReader::Dispose(); }

    ContentManager* ContentManagerPtr() const { return manager_; }
    ::cs::String AssetName() const { return assetName_; }

    // Reads a 7-bit type id and the object that reader produces (null for id 0).
    ::cs::Ref<::cs::Object> ReadObjectRaw(const ::cs::Ref<::cs::Object>& existing = {});

    // ---- used by ContentManager ----
    std::vector<::cs::Ref<ContentTypeReader>> readers_;

private:
    ContentManager* manager_ = nullptr;
    ::cs::String assetName_;
};

class ContentTypeReader : public virtual ::cs::Object
{
public:
    ContentTypeReader() {}
    virtual ::cs::Ref<::cs::Object> ReadBoxed(const ::cs::Ref<ContentReader>& input, const ::cs::Ref<::cs::Object>& existing) = 0;
};

template <class T>
class ContentTypeReader_1 : public ::Microsoft::Xna::Framework::Content::ContentTypeReader
{
public:
    ContentTypeReader_1() {}
    virtual T Read(const ::cs::Ref<ContentReader>&, T) { ::cs::ThrowNotImplemented(); }
    virtual ::cs::Ref<::cs::Object> Read(const ::cs::Ref<ContentReader>& input, const ::cs::Ref<::cs::Object>& existing)
    {
        return ::cs::Ref<::cs::Object>(Read(input, ::cs::cast<typename T::element_type>(existing)));
    }
    ::cs::Ref<::cs::Object> ReadBoxed(const ::cs::Ref<ContentReader>& input, const ::cs::Ref<::cs::Object>& existing) override
    {
        return Read(input, existing);
    }
};

class ContentManager : public virtual ::cs::Object, public virtual ::cs::IDisposable
{
public:
    using ReaderFactory = ::cs::Ref<ContentTypeReader> (*)();

    ContentManager() {}
    explicit ContentManager(const ::cs::Ref<::System::IServiceProvider>& serviceProvider) : services_(serviceProvider) {}
    void Dispose() override;

    template <class T>
    T Load(const ::cs::String& assetName)
    {
        return Cast<T>(LoadObject(assetName, true));
    }
    template <class T>
    T ReadAsset(const ::cs::String& assetName, const ::cs::Ref<::cs::Delegate<void(::cs::Ref<::cs::IDisposable>)>>&)
    {
        return Cast<T>(LoadObject(assetName, false));
    }

    ::cs::String RootDirectory() { return root_; }
    void SetRootDirectory(const ::cs::String& v) { root_ = v; }

    // Registers a reader for the XNB reader type name `typeName` (without the assembly part).
    static void RegisterReader(const char* typeName, ReaderFactory factory);

    // Full path (relative to AppContext.BaseDirectory) of an asset file: RootDirectory/name + extension.
    ::cs::String AssetPath(const ::cs::String& assetName, const char* extension);

private:
    template <class T>
    static T Cast(const ::cs::Ref<::cs::Object>& obj)
    {
        return ::cs::cast<typename T::element_type>(obj);
    }
    ::cs::Ref<::cs::Object> LoadObject(const ::cs::String& assetName, bool cache);
    ::cs::Ref<::cs::Object> ReadXnb(const ::cs::String& assetName);

    ::cs::Ref<::System::IServiceProvider> services_;
    ::cs::String root_ = ::cs::String::Empty;
    std::unordered_map<std::u16string, ::cs::Ref<::cs::Object>> loaded_;
};

}  // namespace Microsoft::Xna::Framework::Content
