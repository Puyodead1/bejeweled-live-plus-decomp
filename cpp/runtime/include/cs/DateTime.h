// System.DateTime and System.TimeSpan (the members the game uses), plus System.Random.
//
// The clock can be overridden so replay tests see the same time in the C# and C++ builds.
#pragma once

#include "Core.h"
#include "String.h"

#include <cstdint>
#include <functional>

namespace cs {

struct TimeSpan
{
    static constexpr int64_t TicksPerMillisecond = 10000;
    static constexpr int64_t TicksPerSecond = 10000000;
    static constexpr int64_t TicksPerMinute = TicksPerSecond * 60;
    static constexpr int64_t TicksPerHour = TicksPerMinute * 60;
    static constexpr int64_t TicksPerDay = TicksPerHour * 24;

    int64_t ticks = 0;

    TimeSpan() = default;
    explicit constexpr TimeSpan(int64_t t) : ticks(t) {}
    TimeSpan(int32_t hours, int32_t minutes, int32_t seconds)
        : ticks((int64_t(hours) * 3600 + int64_t(minutes) * 60 + seconds) * TicksPerSecond) {}
    TimeSpan(int32_t days, int32_t hours, int32_t minutes, int32_t seconds, int32_t milliseconds = 0)
        : ticks(((int64_t(days) * 86400 + int64_t(hours) * 3600 + int64_t(minutes) * 60 + seconds) * 1000 + milliseconds) *
                TicksPerMillisecond) {}

    static TimeSpan FromTicks(int64_t t) { return TimeSpan(t); }
    static TimeSpan FromMilliseconds(double v) { return FromUnits(v, TicksPerMillisecond); }
    static TimeSpan FromSeconds(double v) { return FromUnits(v, TicksPerSecond); }
    static TimeSpan FromMinutes(double v) { return FromUnits(v, TicksPerMinute); }
    static TimeSpan FromHours(double v) { return FromUnits(v, TicksPerHour); }
    static TimeSpan FromDays(double v) { return FromUnits(v, TicksPerDay); }
    static const TimeSpan Zero;

    int64_t Ticks() const { return ticks; }
    int32_t Days() const { return int32_t(ticks / TicksPerDay); }
    int32_t Hours() const { return int32_t((ticks / TicksPerHour) % 24); }
    int32_t Minutes() const { return int32_t((ticks / TicksPerMinute) % 60); }
    int32_t Seconds() const { return int32_t((ticks / TicksPerSecond) % 60); }
    int32_t Milliseconds() const { return int32_t((ticks / TicksPerMillisecond) % 1000); }
    double TotalDays() const { return double(ticks) / TicksPerDay; }
    double TotalHours() const { return double(ticks) / TicksPerHour; }
    double TotalMinutes() const { return double(ticks) / TicksPerMinute; }
    double TotalSeconds() const { return double(ticks) / TicksPerSecond; }
    double TotalMilliseconds() const { return double(ticks) / TicksPerMillisecond; }

    friend TimeSpan operator+(TimeSpan a, TimeSpan b) { return TimeSpan(a.ticks + b.ticks); }
    friend TimeSpan operator-(TimeSpan a, TimeSpan b) { return TimeSpan(a.ticks - b.ticks); }
    friend TimeSpan operator-(TimeSpan a) { return TimeSpan(-a.ticks); }
    friend bool operator==(TimeSpan a, TimeSpan b) { return a.ticks == b.ticks; }
    friend bool operator!=(TimeSpan a, TimeSpan b) { return a.ticks != b.ticks; }
    friend bool operator<(TimeSpan a, TimeSpan b) { return a.ticks < b.ticks; }
    friend bool operator>(TimeSpan a, TimeSpan b) { return a.ticks > b.ticks; }
    friend bool operator<=(TimeSpan a, TimeSpan b) { return a.ticks <= b.ticks; }
    friend bool operator>=(TimeSpan a, TimeSpan b) { return a.ticks >= b.ticks; }

private:
    static TimeSpan FromUnits(double value, int64_t scale);
};

enum class DayOfWeek : int32_t { Sunday = 0, Monday, Tuesday, Wednesday, Thursday, Friday, Saturday };

enum class DateTimeKind : int32_t { Unspecified = 0, Utc = 1, Local = 2 };

struct DateTime
{
    int64_t ticks = 0;  // 100 ns units since 0001-01-01
    DateTimeKind kind = DateTimeKind::Unspecified;

    DateTime() = default;
    explicit DateTime(int64_t t, DateTimeKind k = DateTimeKind::Unspecified) : ticks(t), kind(k) {}
    DateTime(int32_t year, int32_t month, int32_t day, int32_t hour = 0, int32_t minute = 0, int32_t second = 0);

    // Current local / UTC time. Overridable for deterministic replays.
    static DateTime Now();
    static DateTime UtcNow();
    static DateTime Today() { return Now().Date(); }
    static void SetClockOverride(std::function<int64_t()> utcTicks);  // nullptr restores the real clock

    // Windows FILETIME (100 ns since 1601-01-01 UTC).
    int64_t ToFileTime() const;
    int64_t ToFileTimeUtc() const;
    static DateTime FromFileTime(int64_t fileTime);
    static DateTime FromFileTimeUtc(int64_t fileTime);

    DateTime ToLocalTime() const;
    DateTime ToUniversalTime() const;

    int64_t Ticks() const { return ticks; }
    DateTime Date() const { return DateTime(ticks - ticks % TimeSpan::TicksPerDay, kind); }
    TimeSpan TimeOfDay() const { return TimeSpan(ticks % TimeSpan::TicksPerDay); }
    DayOfWeek DayOfWeekValue() const { return DayOfWeek(int32_t((ticks / TimeSpan::TicksPerDay + 1) % 7)); }
    int32_t Year() const;
    int32_t Month() const;
    int32_t Day() const;
    int32_t DayOfYear() const;
    int32_t Hour() const { return int32_t((ticks / TimeSpan::TicksPerHour) % 24); }
    int32_t Minute() const { return int32_t((ticks / TimeSpan::TicksPerMinute) % 60); }
    int32_t Second() const { return int32_t((ticks / TimeSpan::TicksPerSecond) % 60); }
    int32_t Millisecond() const { return int32_t((ticks / TimeSpan::TicksPerMillisecond) % 1000); }

    DateTime AddTicks(int64_t t) const { return DateTime(ticks + t, kind); }
    DateTime Add(TimeSpan t) const { return AddTicks(t.ticks); }
    DateTime AddSeconds(double v) const { return Add(TimeSpan::FromSeconds(v)); }
    DateTime AddDays(double v) const { return Add(TimeSpan::FromDays(v)); }

    static bool IsLeapYear(int32_t year) { return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0); }
    static int32_t DaysInMonth(int32_t year, int32_t month);
    static const DateTime MinValue;
    static const DateTime MaxValue;

    friend TimeSpan operator-(const DateTime& a, const DateTime& b) { return TimeSpan(a.ticks - b.ticks); }
    friend DateTime operator+(const DateTime& a, TimeSpan b) { return a.AddTicks(b.ticks); }
    friend DateTime operator-(const DateTime& a, TimeSpan b) { return a.AddTicks(-b.ticks); }
    friend bool operator==(const DateTime& a, const DateTime& b) { return a.ticks == b.ticks; }
    friend bool operator!=(const DateTime& a, const DateTime& b) { return a.ticks != b.ticks; }
    friend bool operator<(const DateTime& a, const DateTime& b) { return a.ticks < b.ticks; }
    friend bool operator>(const DateTime& a, const DateTime& b) { return a.ticks > b.ticks; }
    friend bool operator<=(const DateTime& a, const DateTime& b) { return a.ticks <= b.ticks; }
    friend bool operator>=(const DateTime& a, const DateTime& b) { return a.ticks >= b.ticks; }

private:
    void GetDate(int32_t& year, int32_t& month, int32_t& day, int32_t& dayOfYear) const;
};

// System.Random with .NET's seeded algorithm (Knuth subtractive generator), so seeded sequences match the
// C# build exactly. `new Random()` is seeded from the clock.
class Random : public virtual Object
{
public:
    Random();
    explicit Random(int32_t seed);

    virtual int32_t Next();
    virtual int32_t Next(int32_t maxValue);
    virtual int32_t Next(int32_t minValue, int32_t maxValue);
    virtual double NextDouble();
    void NextBytes(const Ref<Array<uint8_t>>& buffer);

protected:
    virtual double Sample();

private:
    int32_t InternalSample();
    double GetSampleForLargeRange();

    int32_t seedArray_[56];
    int32_t inext_ = 0;
    int32_t inextp_ = 21;
};

}  // namespace cs
