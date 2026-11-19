// System.IO text readers and writers: StreamReader.ReadToEnd, StreamWriter.WriteLine and Console.Error.
#pragma once
#include "cs/Lang.h"
#include "bcl/System.h"

namespace System::IO {

class TextReader : public ::System::MarshalByRefObject, public virtual ::cs::IDisposable
{
public:
    TextReader() {}
    void Dispose() override {}
    virtual ::cs::String ReadToEnd() = 0;
};

class StreamReader : public ::System::IO::TextReader
{
public:
    StreamReader() {}
    // Decodes UTF-8, or UTF-16 when the stream starts with its byte order mark.
    StreamReader(const ::cs::Ref<::cs::Stream>& stream, bool detectEncodingFromByteOrderMarks);
    void Dispose() override;
    ::cs::String ReadToEnd() override;

private:
    ::cs::Ref<::cs::Stream> stream_;
};

class TextWriter : public ::System::MarshalByRefObject, public virtual ::cs::IDisposable
{
public:
    TextWriter() {}
    void Dispose() override {}
    virtual void WriteLine(const ::cs::String& text) = 0;
};

class StreamWriter : public ::System::IO::TextWriter
{
public:
    StreamWriter() {}
    StreamWriter(const ::cs::Ref<::cs::Stream>& stream, const ::cs::Ref<::cs::Encoding>& encoding);
    void Dispose() override;
    void WriteLine(const ::cs::String& text) override;
    using ::System::IO::TextWriter::WriteLine;

private:
    ::cs::Ref<::cs::Stream> stream_;
    ::cs::Ref<::cs::Encoding> encoding_;
};

}  // namespace System::IO
