#pragma once
#include <cstdint>
#include <limits>
#include <type_traits>
#include <utility>
#include <stdexcept>
#include <ostream>
#include <cmath>
#include <optional>
#include <vector>

#define NX_BIND(name, type) type name
using nx_void = void;
struct nx_bool {
    bool value;
    template<class T> requires std::is_same_v<T,bool>
    constexpr nx_bool(T b) : value(b) {}
    explicit constexpr operator bool() const { return value; }
    constexpr nx_bool operator!() const { return !value; }
    friend constexpr nx_bool operator==(nx_bool a, nx_bool b) { return a.value == b.value; }
    friend constexpr nx_bool operator!=(nx_bool a, nx_bool b) { return a.value != b.value; }
    friend std::ostream& operator<<(std::ostream& o, nx_bool b) { return o << (b.value ? "true" : "false"); }
};

template<class T> using Limits = std::numeric_limits<T>;
template<class T> constexpr bool integer = std::is_integral_v<T>;
template<class From, class To> constexpr bool widens =
    (integer<From> || !integer<To>) &&
    (!std::is_signed_v<From> || std::is_signed_v<To>) &&
    Limits<From>::digits <= Limits<To>::digits;

template<class T, class U> constexpr T checked(U v) {
    if constexpr (integer<T> && integer<U>) {
        if (!std::in_range<T>(v)) throw std::range_error("integer conversion out of range");
    } else if constexpr (integer<T>) {
        // Exclusive upper bound avoids rounding INT64_MAX up to 2^63.
        auto bound = std::ldexp(1.0, Limits<T>::digits);
        if (!(v >= (std::is_signed_v<T> ? -bound : 0) && v < bound) || std::trunc(v) != v)
            throw std::range_error("expected an in-range whole number");
    } else if constexpr (!integer<U>) {
        if (!(v <= Limits<T>::max() && v >= Limits<T>::lowest()))
            throw std::range_error("floating conversion out of range");
    }
    return static_cast<T>(v);
}

template<class T> struct Num {
    T value;
    explicit constexpr Num(T v) : value(v) {}
    template<class U> requires widens<U,T>
    constexpr Num(Num<U> v) : value(static_cast<T>(v.value)) {}
    // Narrowing integers are accepted only for provably fitting constants.
    template<class U> requires (!widens<U,T> && integer<T> && integer<U>)
    consteval Num(Num<U> v) : value(checked<T>(v.value)) {}
    template<class U> requires (!widens<U,T> && !integer<T>)
    consteval Num(Num<U> v) : value(checked<T>(v.value)) {
        if constexpr (integer<U>) {
            // Test discarded bits without converting a rounded float back to int.
            uint64_t magnitude = static_cast<uint64_t>(v.value);
            if constexpr (std::is_signed_v<U>)
                if (v.value < 0) magnitude = uint64_t(0) - magnitude;
            while (magnitude >= (uint64_t(1) << Limits<T>::digits)) {
                if (magnitude & 1) throw "inexact floating constant";
                magnitude >>= 1;
            }
        } else if (static_cast<U>(value) != v.value) throw "inexact floating constant";
    }
    friend std::ostream& operator<<(std::ostream& o, Num n) { return o << +n.value; }
};

#define NX_NUMBER(name, storage) \
    using nx_##name = Num<storage>; \
    template<class U> constexpr nx_##name nx_as_##name(Num<U> n) { \
        return nx_##name(checked<storage>(n.value)); \
    }
NX_NUMBER(i8, int8_t)
NX_NUMBER(i16, int16_t)
NX_NUMBER(i32, int32_t)
NX_NUMBER(i64, int64_t)
NX_NUMBER(u8, uint8_t)
NX_NUMBER(u16, uint16_t)
NX_NUMBER(u32, uint32_t)
NX_NUMBER(u64, uint64_t)
NX_NUMBER(f32, float)
NX_NUMBER(f64, double)
NX_NUMBER(isize, intptr_t)
NX_NUMBER(usize, uintptr_t)
NX_NUMBER(int, int64_t)
NX_NUMBER(float, double)
NX_NUMBER(byte, uint8_t)

#undef NX_NUMBER

template<char... D> consteval auto operator""_nx() {
    constexpr auto n = [] {
        uint64_t v = 0;
        for (char c : {D...}) {
            auto d = c - '0';
            if (v > (UINT64_MAX-d)/10) throw "integer literal too large";
            v = v*10+d;
        }
        return v;
    }();
    if constexpr (n <= INT64_MAX) return nx_int(static_cast<int64_t>(n));
    else return nx_u64(n);
}
constexpr nx_f64 operator""_nx(long double n) { return nx_f64(static_cast<double>(n)); }

template<class A, class B> consteval auto common() {
    if constexpr (widens<A,B>) return B{};
    else if constexpr (widens<B,A>) return A{};
    else if constexpr (widens<A,int16_t> && widens<B,int16_t>) return int16_t{};
    else if constexpr (widens<A,int32_t> && widens<B,int32_t>) return int32_t{};
    else if constexpr (widens<A,int64_t> && widens<B,int64_t>) return int64_t{};
    else if constexpr (widens<A,double> && widens<B,double>) return double{};
    else static_assert(sizeof(A)==0, "no lossless common type: use an explicit as_TYPE conversion");
}

template<class A, class B> using Common = decltype(common<A,B>());
template<class A, class B> constexpr nx_bool operator==(Num<A> a, Num<B> b) {
    using T = Common<A,B>;
    return T(a.value) == T(b.value);
}
template<class A, class B> constexpr nx_bool operator!=(Num<A> a, Num<B> b) {
    using T = Common<A,B>;
    return T(a.value) != T(b.value);
}
template<class A, class B> constexpr nx_bool operator<(Num<A> a, Num<B> b) {
    using T = Common<A,B>;
    return T(a.value) < T(b.value);
}
template<class A, class B> constexpr nx_bool operator<=(Num<A> a, Num<B> b) {
    using T = Common<A,B>;
    return T(a.value) <= T(b.value);
}
template<class A, class B> constexpr nx_bool operator>(Num<A> a, Num<B> b) {
    using T = Common<A,B>;
    return T(a.value) > T(b.value);
}
template<class A, class B> constexpr nx_bool operator>=(Num<A> a, Num<B> b) {
    using T = Common<A,B>;
    return T(a.value) >= T(b.value);
}

template<char Op, class A, class B> constexpr auto arithmetic(Num<A> a, Num<B> b) {
    using T = Common<A,B>;
    T x = a.value, y = b.value;
    if constexpr (integer<T>) {
        constexpr T lo = Limits<T>::lowest(), hi = Limits<T>::max();
        bool overflow = false;
        if constexpr (Op == '+') overflow = y > 0 ? x > hi-y : x < lo-y;
        if constexpr (Op == '-') overflow = y > 0 ? x < lo+y : x > hi+y;
        if constexpr (Op == '*') {
            if (x > 0) overflow = y > 0 ? x > hi/y : y < lo/x;
            if (x < 0) overflow = y > 0 ? x < lo/y : y < hi/x;
        }
        if constexpr (Op == '/' || Op == '%') {
            if (!y) throw std::domain_error("division by zero");
            if constexpr (std::is_signed_v<T>) overflow = x == lo && y == -1;
        }
        if (overflow) throw std::overflow_error("integer overflow");
    }
    if constexpr (Op == '+') return Num<T>(static_cast<T>(x + y));
    if constexpr (Op == '-') return Num<T>(static_cast<T>(x - y));
    if constexpr (Op == '*') return Num<T>(static_cast<T>(x * y));
    if constexpr (Op == '/') return Num<T>(static_cast<T>(x / y));
    if constexpr (Op == '%') return Num<T>(static_cast<T>(x % y));
}
template<class A, class B> constexpr auto operator+(Num<A> a, Num<B> b) { return arithmetic<'+'>(a,b); }
template<class A, class B> constexpr auto operator-(Num<A> a, Num<B> b) { return arithmetic<'-'>(a,b); }
template<class A, class B> constexpr auto operator*(Num<A> a, Num<B> b) { return arithmetic<'*'>(a,b); }
template<class A, class B> constexpr auto operator/(Num<A> a, Num<B> b) { return arithmetic<'/'>(a,b); }
template<class A, class B> constexpr auto operator%(Num<A> a, Num<B> b) { return arithmetic<'%'>(a,b); }
template<class T> constexpr auto operator-(Num<T> n) {
    if constexpr (std::is_unsigned_v<T>) {
        if (n.value > (uint64_t(1)<<63)) throw std::overflow_error("negative literal out of range");
        if (n.value == (uint64_t(1)<<63)) return nx_int(INT64_MIN);
        return nx_int(-static_cast<int64_t>(n.value));
    } else return Num<T>(0) - n;
}
// Homogeneous collections retain the element type across all mutations.
using nx_bytes = std::vector<nx_byte>;
inline nx_bytes nx_buffer() { return {}; }
template<class T> auto nx_list(T first) {
    std::vector<T> items;
    items.push_back(std::move(first));
    return items;
}
template<class T> void nx_push(std::vector<T>& items, std::type_identity_t<T> item) {
    items.push_back(std::move(item));
}
template<class T> nx_usize nx_len(const std::vector<T>& items) { return nx_usize(items.size()); }
template<class T> auto nx_some(T item) { return std::optional<T>(std::move(item)); }
template<class T> auto nx_none_like(const T&) { return std::optional<T>(); }
template<class T> nx_bool nx_present(const std::optional<T>& item) { return item.has_value(); }
template<class T> T nx_value_or(const std::optional<T>& item, std::type_identity_t<T> fallback) {
    return item.value_or(std::move(fallback));
}
template<class T, class I> requires integer<I>
std::optional<T> nx_at(const std::vector<T>& items, Num<I> index) {
    if (!std::in_range<size_t>(index.value) || size_t(index.value) >= items.size()) return {};
    return items[size_t(index.value)];
}
template<class T> std::optional<T> nx_pop(std::vector<T>& items) {
    if (items.empty()) return {};
    auto item = nx_some(T(std::move(items.back())));
    items.pop_back();
    return item;
}
template<class T> T nx_take(std::optional<T>& item) {
    if (!item) throw std::runtime_error("empty optional");
    T result = std::move(*item);
    item.reset();
    return result;
}

// Unicode scalar values are distinct from bytes and numeric code points.
class nx_char {
    uint32_t point;
public:
    template<class I> requires integer<I>
    explicit constexpr nx_char(Num<I> n) : point(checked<uint32_t>(n.value)) {
        if (point > 0x10ffff || (point >= 0xd800 && point <= 0xdfff))
            throw std::range_error("invalid Unicode scalar");
    }
    friend nx_u32 nx_codepoint(nx_char c) { return nx_u32(c.point); }
    friend nx_bool operator==(nx_char a, nx_char b) { return a.point == b.point; }
    friend nx_bool operator!=(nx_char a, nx_char b) { return a.point != b.point; }
    friend std::ostream& operator<<(std::ostream& out, nx_char c) {
        auto n = c.point;
        if (n < 128) return out.put(static_cast<char>(n));
        int tail = n < 0x800 ? 1 : n < 0x10000 ? 2 : 3;
        int prefix = tail == 1 ? 0xc0 : tail == 2 ? 0xe0 : 0xf0;
        out.put(static_cast<char>(prefix | (n >> (6 * tail))));
        while (tail > 0) out.put(static_cast<char>(0x80 | ((n >> (6 * --tail)) & 63)));
        return out;
    }
};
// Normalize the host result of short-circuit expressions at inferred bindings.
template<class T> constexpr auto NuxInfer(T v) {
    if constexpr (std::is_same_v<T, bool>) return nx_bool(v);
    else {
        static_assert(!std::is_arithmetic_v<T> && !std::is_pointer_v<T>, "expected a Nux value");
        return v;
    }
}
