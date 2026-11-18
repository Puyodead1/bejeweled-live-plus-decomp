#include "cs/DateTime.h"

#include "cs/Array.h"
#include "cs/Exceptions.h"

#include <chrono>
#include <cmath>
#include <ctime>
#include <limits>
#include <mutex>

namespace cs {

// ---- TimeSpan ---------------------------------------------------------------------------------------------

const TimeSpan TimeSpan::Zero = TimeSpan(int64_t(0));

// .NET 8: value * scale, truncated to ticks.
TimeSpan TimeSpan::FromUnits(double value, int64_t scale)
{
    if (std::isnan(value)) ThrowArgument("TimeSpan does not accept floating point Not-a-Number values.");
    double ticks = value * double(scale);
    if (ticks > 9223372036854775807.0 || ticks < -9223372036854775808.0)
        Throw(New<OverflowException>(String(u"TimeSpan overflowed because the duration is too long.")));
    if (ticks == 9223372036854775807.0) return TimeSpan(std::numeric_limits<int64_t>::max());
    return TimeSpan(int64_t(ticks));
}

// ---- DateTime ---------------------------------------------------------------------------------------------

namespace {

constexpr int64_t kMaxTicks = 3155378975999999999LL;
constexpr int64_t kUnixEpochTicks = 621355968000000000LL;
constexpr int64_t kFileTimeEpochTicks = 504911232000000000LL;
constexpr int32_t kDaysToMonth365[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365};
constexpr int32_t kDaysToMonth366[] = {0, 31, 60, 91, 121, 152, 182, 213, 244, 274, 305, 335, 366};
constexpr int32_t kDaysPer400Years = 146097;
constexpr int32_t kDaysPer100Years = 36524;
constexpr int32_t kDaysPer4Years = 1461;

std::mutex clockMutex;
std::function<int64_t()> clockOverride;

int64_t RealUtcTicks()
{
    using namespace std::chrono;
    auto since = duration_cast<microseconds>(system_clock::now().time_since_epoch()).count();
    return kUnixEpochTicks + int64_t(since) * 10;
}

bool Overridden()
{
    std::lock_guard<std::mutex> lock(clockMutex);
    return bool(clockOverride);
}

// Local time offset at the given UTC instant. While the clock is overridden local time equals UTC, so
// replays don't depend on the machine's time zone.
int64_t LocalOffsetTicks(int64_t utcTicks)
{
    if (Overridden()) return 0;
    std::time_t t = std::time_t((utcTicks - kUnixEpochTicks) / TimeSpan::TicksPerSecond);
    std::tm local{}, utc{};
#ifdef _WIN32
    if (localtime_s(&local, &t) != 0 || gmtime_s(&utc, &t) != 0) return 0;
#else
    if (localtime_r(&t, &local) == nullptr || gmtime_r(&t, &utc) == nullptr) return 0;
#endif
    // Difference between the two broken-down times, in seconds.
    auto days = [](const std::tm& x) {
        int64_t y = x.tm_year + 1900;
        return y * 365 + y / 4 - y / 100 + y / 400 + x.tm_yday;
    };
    int64_t secs = (days(local) - days(utc)) * 86400 + int64_t(local.tm_hour - utc.tm_hour) * 3600 +
                   int64_t(local.tm_min - utc.tm_min) * 60 + int64_t(local.tm_sec - utc.tm_sec);
    return secs * TimeSpan::TicksPerSecond;
}

int64_t DateToTicks(int32_t year, int32_t month, int32_t day)
{
    if (year < 1 || year > 9999 || month < 1 || month > 12)
        ThrowArgumentOutOfRange(nullptr);
    const int32_t* days = DateTime::IsLeapYear(year) ? kDaysToMonth366 : kDaysToMonth365;
    if (day < 1 || day > days[month] - days[month - 1]) ThrowArgumentOutOfRange(nullptr);
    int64_t y = year - 1;
    int64_t n = y * 365 + y / 4 - y / 100 + y / 400 + days[month - 1] + day - 1;
    return n * TimeSpan::TicksPerDay;
}

}  // namespace

const DateTime DateTime::MinValue = DateTime(int64_t(0));
const DateTime DateTime::MaxValue = DateTime(kMaxTicks);

DateTime::DateTime(int32_t year, int32_t month, int32_t day, int32_t hour, int32_t minute, int32_t second)
{
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59)
        ThrowArgumentOutOfRange(nullptr);
    ticks = DateToTicks(year, month, day) + (int64_t(hour) * 3600 + int64_t(minute) * 60 + second) * TimeSpan::TicksPerSecond;
}

void DateTime::SetClockOverride(std::function<int64_t()> utcTicks)
{
    std::lock_guard<std::mutex> lock(clockMutex);
    clockOverride = std::move(utcTicks);
}

DateTime DateTime::UtcNow()
{
    std::function<int64_t()> f;
    {
        std::lock_guard<std::mutex> lock(clockMutex);
        f = clockOverride;
    }
    return DateTime(f ? f() : RealUtcTicks(), DateTimeKind::Utc);
}

DateTime DateTime::Now()
{
    DateTime utc = UtcNow();
    return DateTime(utc.ticks + LocalOffsetTicks(utc.ticks), DateTimeKind::Local);
}

DateTime DateTime::ToUniversalTime() const
{
    if (kind == DateTimeKind::Utc) return *this;
    // Local -> UTC: the offset at (local - offset) is close enough to the offset at local.
    int64_t offset = LocalOffsetTicks(ticks);
    return DateTime(ticks - offset, DateTimeKind::Utc);
}

DateTime DateTime::ToLocalTime() const
{
    if (kind == DateTimeKind::Local) return *this;
    return DateTime(ticks + LocalOffsetTicks(ticks), DateTimeKind::Local);
}

int64_t DateTime::ToFileTimeUtc() const
{
    int64_t t = (kind == DateTimeKind::Local ? ToUniversalTime().ticks : ticks) - kFileTimeEpochTicks;
    if (t < 0) ThrowArgumentOutOfRange(nullptr);
    return t;
}

int64_t DateTime::ToFileTime() const { return ToUniversalTime().ToFileTimeUtc(); }

DateTime DateTime::FromFileTimeUtc(int64_t fileTime)
{
    if (fileTime < 0 || fileTime > kMaxTicks - kFileTimeEpochTicks) ThrowArgumentOutOfRange("fileTime");
    return DateTime(fileTime + kFileTimeEpochTicks, DateTimeKind::Utc);
}

DateTime DateTime::FromFileTime(int64_t fileTime) { return FromFileTimeUtc(fileTime).ToLocalTime(); }

void DateTime::GetDate(int32_t& year, int32_t& month, int32_t& day, int32_t& dayOfYear) const
{
    int32_t n = int32_t(ticks / TimeSpan::TicksPerDay);
    int32_t y400 = n / kDaysPer400Years;
    n -= y400 * kDaysPer400Years;
    int32_t y100 = n / kDaysPer100Years;
    if (y100 == 4) y100 = 3;
    n -= y100 * kDaysPer100Years;
    int32_t y4 = n / kDaysPer4Years;
    n -= y4 * kDaysPer4Years;
    int32_t y1 = n / 365;
    if (y1 == 4) y1 = 3;
    year = y400 * 400 + y100 * 100 + y4 * 4 + y1 + 1;
    n -= y1 * 365;
    dayOfYear = n + 1;
    bool leap = y1 == 3 && (y4 != 24 || y100 == 3);
    const int32_t* days = leap ? kDaysToMonth366 : kDaysToMonth365;
    int32_t m = (n >> 5) + 1;
    while (n >= days[m]) ++m;
    month = m;
    day = n - days[m - 1] + 1;
}

int32_t DateTime::Year() const { int32_t y, m, d, doy; GetDate(y, m, d, doy); return y; }
int32_t DateTime::Month() const { int32_t y, m, d, doy; GetDate(y, m, d, doy); return m; }
int32_t DateTime::Day() const { int32_t y, m, d, doy; GetDate(y, m, d, doy); return d; }
int32_t DateTime::DayOfYear() const { int32_t y, m, d, doy; GetDate(y, m, d, doy); return doy; }

int32_t DateTime::DaysInMonth(int32_t year, int32_t month)
{
    if (month < 1 || month > 12) ThrowArgumentOutOfRange("month");
    if (year < 1 || year > 9999) ThrowArgumentOutOfRange("year");
    const int32_t* days = IsLeapYear(year) ? kDaysToMonth366 : kDaysToMonth365;
    return days[month] - days[month - 1];
}

// ---- Random (.NET's Net5CompatSeedImpl) --------------------------------------------------------------------

namespace {
constexpr int32_t kMBig = 2147483647;
constexpr int32_t kMSeed = 161803398;
}  // namespace

Random::Random() : Random(int32_t(uint64_t(RealUtcTicks()) * 2654435761u >> 33)) {}

Random::Random(int32_t seed)
{
    int32_t ii = 0;
    int32_t subtraction = seed == INT32_MIN ? INT32_MAX : (seed < 0 ? -seed : seed);
    int32_t mj = kMSeed - subtraction;
    seedArray_[0] = 0;
    seedArray_[55] = mj;
    int32_t mk = 1;
    for (int32_t i = 1; i < 55; ++i)
    {
        if ((ii += 21) >= 55) ii -= 55;
        seedArray_[ii] = mk;
        mk = mj - mk;
        if (mk < 0) mk += kMBig;
        mj = seedArray_[ii];
    }
    for (int32_t k = 1; k < 5; ++k)
    {
        for (int32_t i = 1; i < 56; ++i)
        {
            int32_t n = i + 30;
            if (n >= 55) n -= 55;
            seedArray_[i] -= seedArray_[1 + n];
            if (seedArray_[i] < 0) seedArray_[i] += kMBig;
        }
    }
    inext_ = 0;
    inextp_ = 21;
}

int32_t Random::InternalSample()
{
    int32_t locINext = inext_;
    int32_t locINextp = inextp_;
    if (++locINext >= 56) locINext = 1;
    if (++locINextp >= 56) locINextp = 1;
    int32_t retVal = seedArray_[locINext] - seedArray_[locINextp];
    if (retVal == kMBig) retVal--;
    if (retVal < 0) retVal += kMBig;
    seedArray_[locINext] = retVal;
    inext_ = locINext;
    inextp_ = locINextp;
    return retVal;
}

double Random::Sample() { return InternalSample() * (1.0 / kMBig); }

int32_t Random::Next() { return InternalSample(); }

int32_t Random::Next(int32_t maxValue)
{
    if (maxValue < 0) ThrowArgumentOutOfRange("maxValue");
    return int32_t(Sample() * maxValue);
}

double Random::GetSampleForLargeRange()
{
    int32_t result = InternalSample();
    bool negative = InternalSample() % 2 == 0;
    if (negative) result = -result;
    double d = result;
    d += (INT32_MAX - 1);
    d /= 2.0 * uint32_t(INT32_MAX) - 1;
    return d;
}

int32_t Random::Next(int32_t minValue, int32_t maxValue)
{
    if (minValue > maxValue) ThrowArgumentOutOfRange("minValue");
    int64_t range = int64_t(maxValue) - minValue;
    if (range <= INT32_MAX) return int32_t(Sample() * double(range)) + minValue;
    return int32_t(int64_t(GetSampleForLargeRange() * double(range)) + minValue);
}

double Random::NextDouble() { return Sample(); }

void Random::NextBytes(const Ref<Array<uint8_t>>& buffer)
{
    if (!buffer) ThrowArgumentNull("buffer");
    for (auto& b : *buffer) b = uint8_t(InternalSample() % 256);
}

}  // namespace cs
