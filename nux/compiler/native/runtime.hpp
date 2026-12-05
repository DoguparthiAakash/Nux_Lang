#pragma once
#include "types.hpp"
#include <iostream>
#include <string>
#include <stdexcept>
// Single-owner strings. A moved-from value can be reassigned, but not read.
class Text {
    std::string data;
    bool live = true;
public:
    explicit Text(std::string s) : data(std::move(s)) {}
    Text(const Text&) = delete;
    Text& operator=(const Text&) = delete;
    Text(Text&& other) { *this = std::move(other); }
    Text& operator=(Text&& other) {
        other.get();
        if (this != &other) {
            data = std::move(other.data);
            live = true;
            other.live = false;
        }
        return *this;
    }
    const std::string& get() const {
        if (!live) throw std::runtime_error("use of moved string");
        return data;
    }
    friend std::ostream& operator<<(std::ostream& out, const Text& t) { return out << t.get(); }
    friend Text operator+(const Text& a, const Text& b) { return Text(a.get() + b.get()); }
    friend bool operator==(const Text& a, const Text& b) { return a.get() == b.get(); }
};
inline Text nx_move(Text& t) { return Text(std::move(t)); }
inline Text nx_clone(const Text& t) { return Text(t.get()); }
inline std::ostream* destination = &std::cout;
template<class T> void nx_print(const T& v) { *destination << v; }
template<class T> void nx_println(const T& v) { *destination << v << '\n'; }
inline nx_int nx_input() {
    long long n;
    if (!(std::cin >> n)) throw std::runtime_error("expected integer input");
    return nx_int(n);
}
#ifdef NUX_COMPILER
inline std::istream* source;
inline long long line = 1;
inline long long nx_readbyte() {
    int c = source->get();
    if (source->bad() || c == 0) throw std::runtime_error("invalid source stream");
    if (c == '\n') ++line;
    return c == EOF ? 0 : c;
}
inline void nx_emit(long long c) { destination->put(static_cast<char>(c)); }
inline nx_int nx_readtyped() { return nx_int(nx_readbyte()); }
inline void nx_emit(nx_int c) { nx_emit(c.value); }
inline bool failed(nx_int status) { return status.value != 0; }
inline bool failed(long long status) { return status != 0; }
#endif


