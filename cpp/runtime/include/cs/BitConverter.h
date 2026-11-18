// System.BitConverter (little-endian, like every platform the game runs on).
#pragma once

#include "Array.h"

#include <cstring>

namespace cs::BitConverter {

inline constexpr bool IsLittleEndian = true;

namespace detail {
template <class T>
T Read(const Ref<Array<uint8_t>>& bytes, int32_t index)
{
    if (!bytes) ThrowArgumentNull("value");
    if (uint32_t(index) >= uint32_t(bytes->Length())) ThrowArgumentOutOfRange("startIndex");
    if (index > bytes->Length() - int32_t(sizeof(T))) ThrowArgument("Destination array is not long enough to copy all the items in the collection.");
    T v;
    std::memcpy(&v, bytes->data() + index, sizeof(T));
    return v;
}
template <class T>
Ref<Array<uint8_t>> Bytes(T v)
{
    auto a = New<Array<uint8_t>>(int32_t(sizeof(T)));
    std::memcpy(a->data(), &v, sizeof(T));
    return a;
}
}  // namespace detail

inline int16_t ToInt16(const Ref<Array<uint8_t>>& b, int32_t i) { return detail::Read<int16_t>(b, i); }
inline uint16_t ToUInt16(const Ref<Array<uint8_t>>& b, int32_t i) { return detail::Read<uint16_t>(b, i); }
inline int32_t ToInt32(const Ref<Array<uint8_t>>& b, int32_t i) { return detail::Read<int32_t>(b, i); }
inline uint32_t ToUInt32(const Ref<Array<uint8_t>>& b, int32_t i) { return detail::Read<uint32_t>(b, i); }
inline int64_t ToInt64(const Ref<Array<uint8_t>>& b, int32_t i) { return detail::Read<int64_t>(b, i); }
inline uint64_t ToUInt64(const Ref<Array<uint8_t>>& b, int32_t i) { return detail::Read<uint64_t>(b, i); }
inline float ToSingle(const Ref<Array<uint8_t>>& b, int32_t i) { return detail::Read<float>(b, i); }
inline double ToDouble(const Ref<Array<uint8_t>>& b, int32_t i) { return detail::Read<double>(b, i); }
inline bool ToBoolean(const Ref<Array<uint8_t>>& b, int32_t i) { return detail::Read<uint8_t>(b, i) != 0; }

inline Ref<Array<uint8_t>> GetBytes(bool v) { return detail::Bytes<uint8_t>(v ? 1 : 0); }
inline Ref<Array<uint8_t>> GetBytes(char16_t v) { return detail::Bytes(v); }
inline Ref<Array<uint8_t>> GetBytes(int16_t v) { return detail::Bytes(v); }
inline Ref<Array<uint8_t>> GetBytes(uint16_t v) { return detail::Bytes(v); }
inline Ref<Array<uint8_t>> GetBytes(int32_t v) { return detail::Bytes(v); }
inline Ref<Array<uint8_t>> GetBytes(uint32_t v) { return detail::Bytes(v); }
inline Ref<Array<uint8_t>> GetBytes(int64_t v) { return detail::Bytes(v); }
inline Ref<Array<uint8_t>> GetBytes(uint64_t v) { return detail::Bytes(v); }
inline Ref<Array<uint8_t>> GetBytes(float v) { return detail::Bytes(v); }
inline Ref<Array<uint8_t>> GetBytes(double v) { return detail::Bytes(v); }

}  // namespace cs::BitConverter
