#pragma once
#include <stddef.h>
#include <string.h>

class Form {
public:
    bool parse(const char* body) {
        count = 0;
        if (!body || !*body) return false;
        const char* start = body;
        while (*start) {
            if (count == 6) return false;
            const char* end = strchr(start, '&');
            if (!end) end = start + strlen(start);
            const char* equal = static_cast<const char*>(memchr(start, '=', end - start));
            if (!equal || equal == start) return false;
            if (!decode(start, equal, fields[count].key, sizeof(fields[count].key)) ||
                !decode(equal + 1, end, fields[count].value, sizeof(fields[count].value))) return false;
            if (get(fields[count].key)) return false;
            ++count;
            if (!*end) return true;
            start = end + 1;
            if (!*start) return false;
        }
        return true;
    }
    const char* get(const char* key) const {
        for (size_t i = 0; i < count; ++i) {
            if (strcmp(fields[i].key, key) == 0) return fields[i].value;
        }
        return nullptr;
    }
    size_t size() const { return count; }

private:
    struct Field { char key[16]; char value[80]; };
    Field fields[6]{};
    size_t count = 0;
    static int hex(char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }
    static bool decode(const char* start, const char* end, char* out, size_t capacity) {
        size_t used = 0;
        for (const char* p = start; p < end; ++p) {
            int c = static_cast<unsigned char>(*p);
            if (c == '%') {
                if (end - p < 3 || hex(p[1]) < 0 || hex(p[2]) < 0) return false;
                c = hex(p[1]) * 16 + hex(p[2]);
                p += 2;
            } else if (c == '+') {
                c = ' ';
            }
            if (c < 32 || c > 126 || used + 1 >= capacity) return false;
            out[used++] = static_cast<char>(c);
        }
        out[used] = '\0';
        return true;
    }
};
