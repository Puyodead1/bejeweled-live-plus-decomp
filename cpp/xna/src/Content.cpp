// ContentManager over uncompressed XNB files and the XNA type readers the game's content uses:
//   Texture2DReader, SoundEffectReader, SongReader (+ Int32Reader), ArrayReader`1[[System.Byte]] (+ ByteReader),
//   SpriteFontReader (parsed and discarded: the game draws text with its own fonts).
// XNB layout: "XNB" platform version flags, uint32 size, 7-bit reader count, (string name, int32 version) per reader,
// 7-bit shared resource count, then the root object (7-bit reader index + 1, 0 = null).
#include "stubs/stubs.h"

#include "xna/Audio.h"

#include <cstring>
#include <map>
#include <string>

using ::cs::Ref;
namespace xc = ::Microsoft::Xna::Framework::Content;
namespace xg = ::Microsoft::Xna::Framework::Graphics;
namespace xa = ::Microsoft::Xna::Framework::Audio;
namespace xm = ::Microsoft::Xna::Framework::Media;

namespace bj::audio {
// Audio.cpp: decodes a WAVEFORMATEX (PCM or MS-ADPCM) payload to 16-bit PCM.
std::shared_ptr<Pcm> DecodeWaveFormat(const uint8_t* format, size_t formatSize, const uint8_t* data, size_t dataSize);
}  // namespace bj::audio

namespace {

std::map<std::string, xc::ContentManager::ReaderFactory>& Registry()
{
    static std::map<std::string, xc::ContentManager::ReaderFactory> registry;
    return registry;
}

std::string ReaderKey(const ::cs::String& name)
{
    std::string s = name.ToUtf8();
    size_t comma = s.find(',');
    if (comma != std::string::npos) s.resize(comma);
    return s;
}

std::u16string Normalize(std::u16string s)
{
    for (auto& c : s)
        if (c == u'\\') c = u'/';
    return s;
}

// ---- built-in readers ----------------------------------------------------------------------------------------------

class Texture2DReader : public xc::ContentTypeReader
{
public:
    Ref<::cs::Object> ReadBoxed(const Ref<xc::ContentReader>& input, const Ref<::cs::Object>&) override
    {
        auto format = xg::SurfaceFormat(input->ReadInt32());
        int32_t width = input->ReadInt32();
        int32_t height = input->ReadInt32();
        int32_t levels = input->ReadInt32();
        auto device = Ref<xg::GraphicsDevice>(xg::GraphicsDevice::Current());
        if (!device) ::cs::ThrowInvalidOperation("No graphics device to load textures with");
        auto texture = ::cs::New<xg::Texture2D>(device, width, height, levels > 1, format);
        std::vector<uint8_t> bytes;
        for (int32_t level = 0; level < levels; ++level)
        {
            int32_t size = input->ReadInt32();
            bytes.resize(size_t(size));
            input->BaseStream()->ReadExactly(bytes.data(), size);
            if (level == 0 || levels > 1) texture->SetDataBytes(level, bytes.data(), bytes.size());
        }
        return texture;
    }
};

class SoundEffectReader : public xc::ContentTypeReader
{
public:
    Ref<::cs::Object> ReadBoxed(const Ref<xc::ContentReader>& input, const Ref<::cs::Object>&) override
    {
        int32_t formatSize = input->ReadInt32();
        std::vector<uint8_t> format(static_cast<size_t>(formatSize));
        input->BaseStream()->ReadExactly(format.data(), formatSize);
        int32_t dataSize = input->ReadInt32();
        std::vector<uint8_t> data(static_cast<size_t>(dataSize));
        input->BaseStream()->ReadExactly(data.data(), dataSize);
        int32_t loopStart = input->ReadInt32();
        int32_t loopLength = input->ReadInt32();
        (void)input->ReadInt32();  // duration in ms
        auto pcm = bj::audio::DecodeWaveFormat(format.data(), format.size(), data.data(), data.size());
        if (!pcm) ::cs::ThrowNotSupported("Unsupported sound format");
        pcm->LoopStart = loopStart;
        pcm->LoopLength = loopLength;
        return ::cs::New<xa::SoundEffect>(std::shared_ptr<const bj::audio::Pcm>(std::move(pcm)));
    }
};

class Int32Reader : public xc::ContentTypeReader
{
public:
    Ref<::cs::Object> ReadBoxed(const Ref<xc::ContentReader>& input, const Ref<::cs::Object>&) override
    {
        return ::cs::box(input->ReadInt32());
    }
};

class ByteReader : public xc::ContentTypeReader
{
public:
    Ref<::cs::Object> ReadBoxed(const Ref<xc::ContentReader>& input, const Ref<::cs::Object>&) override
    {
        return ::cs::box(input->ReadByte());
    }
};

class ByteArrayReader : public xc::ContentTypeReader
{
public:
    Ref<::cs::Object> ReadBoxed(const Ref<xc::ContentReader>& input, const Ref<::cs::Object>&) override
    {
        int32_t count = input->ReadInt32();
        auto array = ::cs::New<::cs::Array<uint8_t>>(count);
        if (count > 0) input->BaseStream()->ReadExactly(array->begin(), count);
        return array;
    }
};

class SongReader : public xc::ContentTypeReader
{
public:
    Ref<::cs::Object> ReadBoxed(const Ref<xc::ContentReader>& input, const Ref<::cs::Object>&) override
    {
        ::cs::String file = input->ReadString();
        (void)input->ReadObjectRaw();  // duration (boxed Int32)

        // The file is relative to the .xnb; the WMA is played from its converted .wav (tools/convert-music).
        std::u16string asset = Normalize(input->AssetName().Value());
        size_t slash = asset.find_last_of(u'/');
        std::u16string dir = slash == std::u16string::npos ? std::u16string() : asset.substr(0, slash + 1);
        std::u16string name = Normalize(file.Value());
        size_t dot = name.find_last_of(u'.');
        if (dot != std::u16string::npos) name = name.substr(0, dot);
        ::cs::String relative(dir + name + u".wav");
        ::cs::String path = bcl::ResolveDataPath(relative);
        if (::cs::String::IsNullOrEmpty(path)) path = ::cs::String::Concat(::System::AppContext::BaseDirectory(), relative);
        return ::cs::New<xm::Song>(::cs::String(name), path);
    }
};

class SpriteFontReader : public xc::ContentTypeReader
{
public:
    Ref<::cs::Object> ReadBoxed(const Ref<xc::ContentReader>& input, const Ref<::cs::Object>&) override
    {
        (void)input->ReadObjectRaw();  // texture
        SkipList(input, 16);           // glyph rectangles
        SkipList(input, 16);           // cropping rectangles
        // characters: List<char>, each a UTF-8 char
        if (input->Read7BitEncodedInt() != 0)
        {
            int32_t count = input->ReadInt32();
            for (int32_t i = 0; i < count; ++i) (void)input->ReadChar();
        }
        (void)input->ReadInt32();   // line spacing
        (void)input->ReadSingle();  // spacing
        SkipList(input, 12);        // kerning (Vector3)
        if (input->ReadByte() != 0) (void)input->ReadChar();  // default character
        return ::cs::New<xg::SpriteFont>();
    }

private:
    static void SkipList(const Ref<xc::ContentReader>& input, int elementSize)
    {
        if (input->Read7BitEncodedInt() == 0) return;
        int32_t count = input->ReadInt32();
        std::vector<uint8_t> skip(size_t(count) * size_t(elementSize));
        if (!skip.empty()) input->BaseStream()->ReadExactly(skip.data(), int32_t(skip.size()));
    }
};

// A reader the XNB names but nothing here implements: only an error if an object of that type is actually read
// (SpriteFontReader, for one, parses its lists itself, so their readers are listed but never called).
class MissingReader : public xc::ContentTypeReader
{
public:
    explicit MissingReader(::cs::String name) : name_(std::move(name)) {}
    Ref<::cs::Object> ReadBoxed(const Ref<xc::ContentReader>& input, const Ref<::cs::Object>&) override
    {
        ::cs::Throw(::cs::New<xc::ContentLoadException>(::cs::String::Concat(
            ::cs::String(u"No content reader for "), name_, ::cs::String(u" in "), input->AssetName())));
    }

private:
    ::cs::String name_;
};

template <class R>
Ref<xc::ContentTypeReader> Make()
{
    return Ref<xc::ContentTypeReader>(::cs::New<R>());
}

void RegisterBuiltins()
{
    static bool done = false;
    if (done) return;
    done = true;
    auto& r = Registry();
    r.emplace("Microsoft.Xna.Framework.Content.Texture2DReader", &Make<Texture2DReader>);
    r.emplace("Microsoft.Xna.Framework.Content.SoundEffectReader", &Make<SoundEffectReader>);
    r.emplace("Microsoft.Xna.Framework.Content.SongReader", &Make<SongReader>);
    r.emplace("Microsoft.Xna.Framework.Content.Int32Reader", &Make<Int32Reader>);
    r.emplace("Microsoft.Xna.Framework.Content.ByteReader", &Make<ByteReader>);
    r.emplace("Microsoft.Xna.Framework.Content.ArrayReader`1[[System.Byte", &Make<ByteArrayReader>);
    r.emplace("Microsoft.Xna.Framework.Content.SpriteFontReader", &Make<SpriteFontReader>);
}

}  // namespace

namespace Microsoft::Xna::Framework::Content {

Ref<::cs::Object> ContentReader::ReadObjectRaw(const Ref<::cs::Object>& existing)
{
    int32_t id = Read7BitEncodedInt();
    if (id == 0) return nullptr;
    if (id < 0 || size_t(id) > readers_.size()) ::cs::ThrowInvalidOperation("Bad XNB type reader index");
    return readers_[size_t(id - 1)]->ReadBoxed(Ref<ContentReader>(this), existing);
}

void ContentManager::RegisterReader(const char* typeName, ReaderFactory factory)
{
    RegisterBuiltins();
    Registry()[typeName] = factory;
}

void ContentManager::Dispose()
{
    loaded_.clear();
}

::cs::String ContentManager::AssetPath(const ::cs::String& assetName, const char* extension)
{
    std::u16string path = Normalize(root_.IsNull() ? std::u16string() : root_.Value());
    if (!path.empty() && path.back() != u'/') path += u'/';
    path += Normalize(assetName.Value());
    for (const char* e = extension; *e; ++e) path += char16_t(*e);
    return ::cs::String(std::move(path));
}

Ref<::cs::Object> ContentManager::LoadObject(const ::cs::String& assetName, bool cache)
{
    if (assetName.IsNull()) ::cs::ThrowArgumentNull("assetName");
    std::u16string key = Normalize(assetName.Value());
    if (cache)
    {
        auto it = loaded_.find(key);
        if (it != loaded_.end()) return it->second;
    }
    Ref<::cs::Object> obj = ReadXnb(assetName);
    if (cache) loaded_[key] = obj;
    return obj;
}

Ref<::cs::Object> ContentManager::ReadXnb(const ::cs::String& assetName)
{
    RegisterBuiltins();
    ::cs::String relative = AssetPath(assetName, ".xnb");
    Ref<::cs::Stream> stream;
    try
    {
        stream = ::Microsoft::Xna::Framework::TitleContainer::OpenStream(relative);
    }
    catch (const Ref<::cs::Exception>&)
    {
        ::cs::Throw(::cs::New<ContentLoadException>(::cs::String::Concat(::cs::String(u"File not found: "), relative)));
    }

    auto reader = ::cs::New<ContentReader>(stream, this, relative);
    uint8_t header[6];
    stream->ReadExactly(header, 6);
    if (header[0] != 'X' || header[1] != 'N' || header[2] != 'B')
        ::cs::Throw(::cs::New<ContentLoadException>(::cs::String::Concat(::cs::String(u"Not an XNB file: "), relative)));
    if (header[5] & 0x80)
        ::cs::Throw(::cs::New<ContentLoadException>(::cs::String::Concat(::cs::String(u"Compressed XNB not supported: "), relative)));
    (void)reader->ReadInt32();  // file size

    int32_t readerCount = reader->Read7BitEncodedInt();
    for (int32_t i = 0; i < readerCount; ++i)
    {
        ::cs::String name = reader->ReadString();
        (void)reader->ReadInt32();  // reader version
        auto it = Registry().find(ReaderKey(name));
        reader->readers_.push_back(it != Registry().end() ? it->second() : Ref<ContentTypeReader>(::cs::New<MissingReader>(name)));
    }
    int32_t shared = reader->Read7BitEncodedInt();
    Ref<::cs::Object> obj = reader->ReadObjectRaw();
    for (int32_t i = 0; i < shared; ++i) (void)reader->ReadObjectRaw();
    reader->Dispose();
    return obj;
}

}  // namespace Microsoft::Xna::Framework::Content
