#include "stubs/stubs.h"

#include <cstdio>
#include <vector>

using ::cs::Ref;
using ::cs::String;

namespace System::IO {

StreamReader::StreamReader(const Ref<::cs::Stream>& stream, bool) : stream_(stream)
{
    if (!stream) ::cs::ThrowArgumentNull("stream");
}

void StreamReader::Dispose()
{
    if (stream_) stream_->Dispose();
    stream_ = nullptr;
}

String StreamReader::ReadToEnd()
{
    if (!stream_) ::cs::ThrowInvalidOperation("reader is closed");
    std::vector<uint8_t> bytes;
    auto buffer = ::cs::New<::cs::Array<uint8_t>>(4096);
    for (;;)
    {
        int32_t n = stream_->Read(buffer, 0, buffer->Length());
        if (n <= 0) break;
        bytes.insert(bytes.end(), buffer->begin(), buffer->begin() + n);
    }
    if (bytes.size() >= 2 && ((bytes[0] == 0xFF && bytes[1] == 0xFE) || (bytes[0] == 0xFE && bytes[1] == 0xFF)))
    {
        bool little = bytes[0] == 0xFF;
        std::u16string s;
        for (size_t i = 2; i + 1 < bytes.size(); i += 2)
            s.push_back(little ? char16_t(bytes[i] | (bytes[i + 1] << 8)) : char16_t((bytes[i] << 8) | bytes[i + 1]));
        return String(std::move(s));
    }
    size_t start = bytes.size() >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF ? 3 : 0;
    return String::FromUtf8(std::string_view(reinterpret_cast<const char*>(bytes.data()) + start, bytes.size() - start));
}

StreamWriter::StreamWriter(const Ref<::cs::Stream>& stream, const Ref<::cs::Encoding>& encoding)
    : stream_(stream), encoding_(encoding ? encoding : ::cs::Encoding::UTF8())
{
    if (!stream) ::cs::ThrowArgumentNull("stream");
    // Encoding.UTF8 and Encoding.Unicode write their byte order mark at the start of a stream.
    if (stream_->CanSeek() && stream_->Position() == 0)
    {
        if (encoding_.get() == ::cs::Encoding::UTF8().get())
        {
            stream_->WriteByte(0xEF);
            stream_->WriteByte(0xBB);
            stream_->WriteByte(0xBF);
        }
        else if (encoding_.get() == ::cs::Encoding::Unicode().get())
        {
            stream_->WriteByte(0xFF);
            stream_->WriteByte(0xFE);
        }
    }
}

void StreamWriter::Dispose()
{
    if (stream_)
    {
        stream_->Flush();
        stream_->Dispose();
    }
    stream_ = nullptr;
}

void StreamWriter::WriteLine(const String& text)
{
    if (!stream_) ::cs::ThrowInvalidOperation("writer is closed");
    // Environment.NewLine of the Windows build the save files come from.
    String line = String::Concat(text.IsNull() ? String::Empty : text, String(u"\r\n"));
    auto bytes = encoding_->GetBytes(line);
    stream_->Write(bytes, 0, bytes->Length());
}

namespace {
class ConsoleErrorWriter final : public TextWriter
{
public:
    void WriteLine(const String& text) override
    {
        std::string s = text.IsNull() ? std::string() : text.ToUtf8();
        std::fprintf(stderr, "%s\n", s.c_str());
        std::fflush(stderr);
    }
};
}  // namespace

}  // namespace System::IO

namespace System {
Ref<::System::IO::TextWriter> Console::Error()
{
    static Ref<::System::IO::TextWriter> writer = ::cs::New<::System::IO::ConsoleErrorWriter>();
    return writer;
}
}  // namespace System
