#pragma once
#include <cstdint>
#include <cstdio>
#include <string>
#include <type_traits>

class String {
public:
    String() = default;
    String(const char* value) : text(value ? value : "") {}
    String(const std::string& value) : text(value) {}
    String(char value) : text(1, value) {}
    template<typename T, typename = typename std::enable_if<std::is_integral<T>::value>::type>
    String(T value) : text(std::to_string(value)) {}
    const char* c_str() const { return text.c_str(); }
    size_t length() const { return text.size(); }
    bool isEmpty() const { return text.empty(); }
    bool startsWith(const String& prefix) const { return text.rfind(prefix.text, 0) == 0; }
    int indexOf(char c, int from = 0) const {
        size_t result = text.find(c, from);
        return result == std::string::npos ? -1 : static_cast<int>(result);
    }
    String substring(int from, int to) const { return text.substr(from, to - from); }
    String substring(int from) const { return text.substr(from); }
    String& operator+=(const String& value) { text += value.text; return *this; }
    friend String operator+(const String& a, const String& b) { return a.text + b.text; }
    friend bool operator==(const String& a, const String& b) { return a.text == b.text; }
    friend bool operator!=(const String& a, const String& b) { return !(a == b); }
private:
    std::string text;
};

struct SerialStub {
    void println(const char* message) { std::puts(message); }
    template<typename... Args> void printf(const char* format, Args... args) { std::printf(format, args...); }
};
inline SerialStub Serial;
