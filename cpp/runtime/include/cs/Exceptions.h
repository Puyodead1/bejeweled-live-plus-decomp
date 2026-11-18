// C# exception hierarchy (the part the game and engine use).
//
// `throw new X(...)` becomes `cs::Throw(cs::New<X>(...))`, which throws a Ref<Exception>.
// `catch (X e)` becomes `catch (const cs::Ref<cs::Exception>& ex)` plus a type test that rethrows.
#pragma once

#include "Core.h"
#include "String.h"

namespace cs {

class Exception : public virtual Object
{
public:
    Exception() = default;
    explicit Exception(String message) : message_(std::move(message)) {}
    Exception(String message, Ref<Exception> inner) : message_(std::move(message)), inner_(std::move(inner)) {}

    virtual String Message();
    Ref<Exception> InnerException() { return inner_; }
    String ToString() override;

protected:
    // Message used when none was given (C# shows a type-specific default).
    virtual const char16_t* DefaultMessage() const { return u"Exception of type 'System.Exception' was thrown."; }

private:
    String message_;
    Ref<Exception> inner_;
};

#define CS_DECLARE_EXCEPTION(Name, Base, Default)                                                   \
    class Name : public Base                                                                        \
    {                                                                                               \
    public:                                                                                         \
        Name() = default;                                                                           \
        explicit Name(String message) : Base(std::move(message)) {}                                \
        Name(String message, Ref<Exception> inner) : Base(std::move(message), std::move(inner)) {} \
                                                                                                    \
    protected:                                                                                      \
        const char16_t* DefaultMessage() const override { return Default; }                        \
    };

CS_DECLARE_EXCEPTION(SystemException, Exception, u"System error.")
CS_DECLARE_EXCEPTION(NullReferenceException, SystemException, u"Object reference not set to an instance of an object.")
CS_DECLARE_EXCEPTION(IndexOutOfRangeException, SystemException, u"Index was outside the bounds of the array.")
CS_DECLARE_EXCEPTION(InvalidCastException, SystemException, u"Specified cast is not valid.")
CS_DECLARE_EXCEPTION(ArgumentException, SystemException, u"Value does not fall within the expected range.")
CS_DECLARE_EXCEPTION(ArgumentNullException, ArgumentException, u"Value cannot be null.")
CS_DECLARE_EXCEPTION(ArgumentOutOfRangeException, ArgumentException, u"Specified argument was out of the range of valid values.")
CS_DECLARE_EXCEPTION(InvalidOperationException, SystemException, u"Operation is not valid due to the current state of the object.")
CS_DECLARE_EXCEPTION(NotImplementedException, SystemException, u"The method or operation is not implemented.")
CS_DECLARE_EXCEPTION(NotSupportedException, SystemException, u"Specified method is not supported.")
CS_DECLARE_EXCEPTION(KeyNotFoundException, SystemException, u"The given key was not present in the dictionary.")
CS_DECLARE_EXCEPTION(FormatException, SystemException, u"One of the identified items was in an invalid format.")
CS_DECLARE_EXCEPTION(ArithmeticException, SystemException, u"Overflow or underflow in the arithmetic operation.")
CS_DECLARE_EXCEPTION(OverflowException, ArithmeticException, u"Arithmetic operation resulted in an overflow.")
CS_DECLARE_EXCEPTION(DivideByZeroException, ArithmeticException, u"Attempted to divide by zero.")
CS_DECLARE_EXCEPTION(IOException, SystemException, u"I/O error occurred.")
CS_DECLARE_EXCEPTION(EndOfStreamException, IOException, u"Unable to read beyond the end of the stream.")
CS_DECLARE_EXCEPTION(FileNotFoundException, IOException, u"Unable to find the specified file.")
CS_DECLARE_EXCEPTION(DirectoryNotFoundException, IOException, u"Could not find a part of the path.")
CS_DECLARE_EXCEPTION(UnauthorizedAccessException, SystemException, u"Attempted to perform an unauthorized operation.")

#undef CS_DECLARE_EXCEPTION

// Throws a C# exception. Always throws the static type Ref<Exception>, so one catch clause sees them all.
[[noreturn]] void Throw(const Ref<Exception>& ex);

// For `throw;` inside a typed-catch emulation: rethrows the exception being handled.
[[noreturn]] inline void Rethrow() { throw; }

}  // namespace cs
