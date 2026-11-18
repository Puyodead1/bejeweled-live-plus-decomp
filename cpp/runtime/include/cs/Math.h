// System.Math, numeric conversions with C# semantics, Convert, and integer helpers the transpiler emits.
#pragma once

#include "Core.h"
#include "String.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace cs {

// ---- conversions ------------------------------------------------------------------------------------------

// (int)x, (long)x etc. for a float/double, as .NET 8 on x64 does it: truncation, and the "integer indefinite"
// value (MinValue) for NaN or anything out of range. int16/uint16/int8/uint8 convert through int32 and uint32
// through int64, which is what the JIT emits; uint64 uses the runtime's DBL2ULNG helper.
template <class I, class F>
I FloatToInt(F value)
{
    static_assert(std::is_integral_v<I> && std::is_floating_point_v<F>);
    double v = double(value);
    if constexpr (std::is_same_v<I, int64_t>)
    {
        if (!(v >= -9223372036854775808.0 && v < 9223372036854775808.0)) return INT64_MIN;
        return int64_t(v);
    }
    else if constexpr (std::is_same_v<I, uint64_t>)
    {
        constexpr double two63 = 9223372036854775808.0;
        if (v < two63) return uint64_t(FloatToInt<int64_t>(v));
        return uint64_t(FloatToInt<int64_t>(v - two63)) + 0x8000000000000000ULL;
    }
    else if constexpr (std::is_same_v<I, uint32_t>)
    {
        return uint32_t(FloatToInt<int64_t>(v));
    }
    else
    {
        int32_t r = (v > -2147483649.0 && v < 2147483648.0) ? int32_t(v) : INT32_MIN;
        return I(r);
    }
}

// Integer division and remainder: C# throws on a zero divisor and on MinValue / -1.
template <class I>
I Div(I a, I b)
{
    if (b == 0) ThrowDivideByZero();
    if constexpr (std::is_signed_v<I>)
        if (b == -1)
        {
            if (a == std::numeric_limits<I>::min()) ThrowOverflow();
            return I(-a);
        }
    return I(a / b);
}

template <class I>
I Rem(I a, I b)
{
    if (b == 0) ThrowDivideByZero();
    if constexpr (std::is_signed_v<I>)
        if (b == -1)
        {
            if (a == std::numeric_limits<I>::min()) ThrowOverflow();
            return 0;
        }
    return I(a % b);
}

// Shifts mask their count like C#: by 31 for 32-bit operands and 63 for 64-bit ones.
inline int32_t Shl(int32_t v, int32_t n) { return int32_t(uint32_t(v) << (n & 31)); }
inline uint32_t Shl(uint32_t v, int32_t n) { return v << (n & 31); }
inline int64_t Shl(int64_t v, int32_t n) { return int64_t(uint64_t(v) << (n & 63)); }
inline uint64_t Shl(uint64_t v, int32_t n) { return v << (n & 63); }
inline int32_t Shr(int32_t v, int32_t n) { return v >> (n & 31); }
inline uint32_t Shr(uint32_t v, int32_t n) { return v >> (n & 31); }
inline int64_t Shr(int64_t v, int32_t n) { return v >> (n & 63); }
inline uint64_t Shr(uint64_t v, int32_t n) { return v >> (n & 63); }

// Wrapping arithmetic for int32/int64 regardless of compiler flags.
template <class I>
I WrapAdd(I a, I b) { using U = std::make_unsigned_t<I>; return I(U(a) + U(b)); }
template <class I>
I WrapSub(I a, I b) { using U = std::make_unsigned_t<I>; return I(U(a) - U(b)); }
template <class I>
I WrapMul(I a, I b) { using U = std::make_unsigned_t<I>; return I(U(a) * U(b)); }
template <class I>
I WrapNeg(I a) { using U = std::make_unsigned_t<I>; return I(U(0) - U(a)); }

// ---- System.Math ------------------------------------------------------------------------------------------

namespace Math {

inline constexpr double PI = 3.14159265358979323846;
inline constexpr double E = 2.7182818284590452354;

[[noreturn]] void ThrowArithmetic();

template <class T>
T Abs(T v)
{
    if constexpr (std::is_floating_point_v<T>)
        return std::fabs(v);
    else
    {
        if constexpr (std::is_signed_v<T>)
            if (v == std::numeric_limits<T>::min()) ThrowOverflow();
        return v < 0 ? T(-v) : v;
    }
}

// .NET Core 3.0+: NaN propagates, and +0 is greater than -0.
template <class T>
T Max(T a, T b)
{
    if constexpr (std::is_floating_point_v<T>)
    {
        if (a != b) return std::isnan(a) ? a : (b < a ? a : b);
        return std::signbit(b) ? a : b;
    }
    else
        return a < b ? b : a;
}

template <class T>
T Min(T a, T b)
{
    if constexpr (std::is_floating_point_v<T>)
    {
        if (a != b) return std::isnan(a) ? a : (a < b ? a : b);
        return std::signbit(a) ? a : b;
    }
    else
        return a < b ? a : b;
}

template <class T>
T Clamp(T v, T lo, T hi)
{
    if (lo > hi) ThrowArgument("'min' cannot be greater than max.");
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

template <class T>
int32_t Sign(T v)
{
    if constexpr (std::is_floating_point_v<T>)
        if (std::isnan(v)) ThrowArithmetic();
    return v > 0 ? 1 : (v < 0 ? -1 : 0);
}

inline double Sin(double v) { return std::sin(v); }
inline double Cos(double v) { return std::cos(v); }
inline double Tan(double v) { return std::tan(v); }
inline double Asin(double v) { return std::asin(v); }
inline double Acos(double v) { return std::acos(v); }
inline double Atan(double v) { return std::atan(v); }
inline double Atan2(double y, double x) { return std::atan2(y, x); }
inline double Sqrt(double v) { return std::sqrt(v); }
inline double Pow(double x, double y) { return std::pow(x, y); }
inline double Exp(double v) { return std::exp(v); }
inline double Log(double v) { return std::log(v); }
inline double Log(double v, double base) { return std::log(v) / std::log(base); }
inline double Log10(double v) { return std::log10(v); }
inline double Floor(double v) { return std::floor(v); }
inline double Ceiling(double v) { return std::ceil(v); }
inline double Truncate(double v) { return std::trunc(v); }
inline double IEEERemainder(double x, double y) { return std::remainder(x, y); }

// Math.Round: to nearest, ties to even.
inline double Round(double v) { return std::nearbyint(v); }
double Round(double v, int32_t digits);
enum class MidpointRounding : int32_t { ToEven = 0, AwayFromZero = 1 };
double Round(double v, MidpointRounding mode);

}  // namespace Math

// ---- System.Convert ---------------------------------------------------------------------------------------

namespace Convert {
// Convert.ToInt32(double): rounds half to even, throws OverflowException out of range.
int32_t ToInt32(double v);
inline int32_t ToInt32(float v) { return ToInt32(double(v)); }
inline int32_t ToInt32(int64_t v)
{
    if (v < INT32_MIN || v > INT32_MAX) ThrowOverflow();
    return int32_t(v);
}
inline int32_t ToInt32(int32_t v) { return v; }
inline int32_t ToInt32(bool v) { return v ? 1 : 0; }
int32_t ToInt32(const String& s);  // null gives 0
double ToDouble(const String& s);  // null gives 0
inline double ToDouble(double v) { return v; }
inline double ToDouble(int64_t v) { return double(v); }
inline double ToDouble(int32_t v) { return double(v); }
inline double ToDouble(float v) { return double(v); }
bool ToBoolean(const String& s);
}  // namespace Convert

// float.IsNaN etc.
inline bool IsNaN(double v) { return std::isnan(v); }
inline bool IsInfinity(double v) { return std::isinf(v); }

}  // namespace cs
