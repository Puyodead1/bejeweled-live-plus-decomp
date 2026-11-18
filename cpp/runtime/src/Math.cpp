#include "cs/Math.h"

#include "cs/Exceptions.h"

namespace cs {

namespace Math {

void ThrowArithmetic()
{
    Throw(New<ArithmeticException>(String(u"Function does not accept floating point Not-a-Number values.")));
}

// .NET: scale by 10^digits, round to even, scale back (only below 1e16, where it can make a difference).
double Round(double v, int32_t digits)
{
    static const double kPower10[] = {1e0, 1e1, 1e2,  1e3,  1e4,  1e5,  1e6,  1e7,
                                      1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15};
    if (digits < 0 || digits > 15) ThrowArgumentOutOfRange("digits");
    if (std::fabs(v) < 1e16)
    {
        double p = kPower10[digits];
        v *= p;
        v = std::nearbyint(v);
        v /= p;
    }
    return v;
}

double Round(double v, MidpointRounding mode)
{
    if (mode == MidpointRounding::ToEven) return std::nearbyint(v);
    // .NET 8: Truncate(value + CopySign(BitDecrement(0.5), value))
    return std::trunc(v + std::copysign(0.49999999999999994, v));
}

}  // namespace Math

namespace Convert {

int32_t ToInt32(double v)
{
    if (v >= -2147483648.5 && v < 2147483647.5)
    {
        double r = std::nearbyint(v);
        return int32_t(r);
    }
    ThrowOverflow();
}

int32_t ToInt32(const String& s)
{
    if (s.IsNull()) return 0;
    return Parse<int32_t>(s);
}

double ToDouble(const String& s)
{
    if (s.IsNull()) return 0;
    return Parse<double>(s);
}

bool ToBoolean(const String& s)
{
    if (s.IsNull()) return false;
    return Parse<bool>(s);
}

}  // namespace Convert

}  // namespace cs
