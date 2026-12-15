#include "json.h"

#include <limits.h>
#include <stdint.h>
#include <string.h>

/* Keep stack use predictable even with hostile input. */
#define MAX_DEPTH 16

static const char *space(const char *p)
{
    while (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r')
        ++p;
    return p;
}

static bool hex4(const char **p, uint32_t *result)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) {
        unsigned char c = (unsigned char)*(*p)++;
        v <<= 4;
        if (c >= '0' && c <= '9') v += (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') v += (unsigned)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v += (unsigned)(c - 'A' + 10);
        else return false;
    }
    *result = v;
    return true;
}

/* Decode one Unicode scalar. Reject embedded NULs in C strings. */
static bool scalar(const char **p, uint32_t *out)
{
    uint32_t c = (unsigned char)*(*p)++;
    if (c < 0x20) return false;
    if (c == '\\') {
        switch (*(*p)++) {
        case '"': c = '"'; break;
        case '\\': c = '\\'; break;
        case '/': c = '/'; break;
        case 'b': c = '\b'; break;
        case 'f': c = '\f'; break;
        case 'n': c = '\n'; break;
        case 'r': c = '\r'; break;
        case 't': c = '\t'; break;
        case 'u':
            if (!hex4(p, &c) || !c) return false;
            if (c >= 0xd800 && c <= 0xdbff) {
                uint32_t low;
                if (*(*p)++ != '\\' || *(*p)++ != 'u' || !hex4(p, &low)
                    || low < 0xdc00 || low > 0xdfff) return false;
                c = 0x10000 + ((c - 0xd800) << 10) + (low - 0xdc00);
            }
            break;
        default: return false;
        }
    } else if (c >= 0x80) {
        if (c < 0xc2 || c > 0xf4) return false;
        int n = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
        c &= 0x3fu >> n;
        for (int i = 0; i < n; ++i) {
            uint32_t next = (unsigned char)*(*p)++;
            if ((next & 0xc0) != 0x80) return false;
            c = (c << 6) | (next & 63);
        }
        if ((n == 2 && c < 0x800) || (n == 3 && c < 0x10000)) return false;
    }
    if ((c >= 0xd800 && c <= 0xdfff) || c > 0x10ffff) return false;
    *out = c;
    return true;
}

/* During validation, skip the output step. During lookup, compare the
   decoded key directly without allocating a temporary key buffer. */
static const char *string_end(const char *p, char *out, size_t cap,
                              const char *key, bool *match)
{
    if (*p++ != '"') return NULL;
    while (*p != '"') {
        uint32_t c;
        if (!scalar(&p, &c)) return NULL;
        if (!out && !key) continue;
        unsigned char bytes[4];
        size_t n = c < 128 ? 1 : c < 2048 ? 2 : c < 65536 ? 3 : 4;
        for (size_t i = n - 1; i > 0; --i) {
            bytes[i] = (unsigned char)(0x80 | (c & 63));
            c >>= 6;
        }
        bytes[0] = (unsigned char)(c | (n == 1 ? 0u : n == 2 ? 0xc0u :
                                        n == 3 ? 0xe0u : 0xf0u));
        if (out) {
            if (n >= cap) return NULL;
            memcpy(out, bytes, n);
            out += n;
            cap -= n;
        }
        if (key) {
            for (size_t i = 0; i < n; ++i) {
                if ((unsigned char)*key++ != bytes[i]) {
                    key = NULL;
                    break;
                }
            }
        }
    }
    if (out) *out = '\0';
    if (match) *match = key && !*key;
    return p + 1;
}

static bool digit(char c) { return c >= '0' && c <= '9'; }

static const char *number_end(const char *p)
{
    if (*p == '-') ++p;
    if (!digit(*p)) return NULL;
    if (*p == '0') ++p;
    else while (digit(*p)) ++p;
    if (*p == '.') {
        if (!digit(*++p)) return NULL;
        while (digit(*p)) ++p;
    }
    if (*p == 'e' || *p == 'E') {
        ++p;
        if (*p == '+' || *p == '-') ++p;
        if (!digit(*p)) return NULL;
        while (digit(*p)) ++p;
    }
    return p;
}

static const char *value_end(const char *p, unsigned depth)
{
    switch (*p) {
    case '"': return string_end(p, NULL, 0, NULL, NULL);
    case 't': return strncmp(p, "true", 4) ? NULL : p + 4;
    case 'f': return strncmp(p, "false", 5) ? NULL : p + 5;
    case 'n': return strncmp(p, "null", 4) ? NULL : p + 4;
    case '[': case '{': break;
    default: return number_end(p);
    }

    if (!depth) return NULL;
    bool object = *p == '{';
    char end = object ? '}' : ']';
    p = space(p + 1);
    if (*p == end) return p + 1;
    for (;;) {
        if (object) {
            p = string_end(p, NULL, 0, NULL, NULL);
            if (!p || *(p = space(p)) != ':') return NULL;
            p = space(p + 1);
        }
        p = value_end(p, depth - 1);
        if (!p) return NULL;
        p = space(p);
        if (*p == end) return p + 1;
        if (*p != ',') return NULL;
        p = space(p + 1);
    }
}

bool j_valid(const char *json)
{
    const char *end = json ? value_end(space(json), MAX_DEPTH) : NULL;
    return end && !*space(end);
}

bool j_object(const char *value)
{
    return value && *space(value) == '{';
}

const char *j_get(const char *object, const char *key)
{
    if (!key || !j_object(object)) return NULL;
    const char *p = space(space(object) + 1);
    while (*p == '"') {
        bool match;
        p = string_end(p, NULL, 0, key, &match);
        if (!p || *(p = space(p)) != ':') return NULL;
        p = space(p + 1);
        if (match) return p;
        p = value_end(p, MAX_DEPTH);
        if (!p || *(p = space(p)) != ',') break;
        p = space(p + 1);
    }
    return NULL;
}

static int walk_array(const char *p, size_t index, const char **item)
{
    if (!p || *(p = space(p)) != '[') return -1;
    p = space(p + 1);
    if (*p == ']') return 0;
    int count = 0;
    for (;;) {
        if (item && (size_t)count == index) {
            *item = p;
            return count;
        }
        p = value_end(p, MAX_DEPTH);
        if (!p || count == INT_MAX) return -1;
        ++count;
        p = space(p);
        if (*p == ']') return count;
        if (*p != ',') return -1;
        p = space(p + 1);
    }
}

int j_count(const char *array) { return walk_array(array, 0, NULL); }

const char *j_at(const char *array, size_t index)
{
    const char *item = NULL;
    walk_array(array, index, &item);
    return item;
}

bool j_string(const char *value, char *out, size_t capacity)
{
    if (!out || !capacity) return false;
    if (value && string_end(space(value), out, capacity, NULL, NULL)) return true;
    *out = '\0';
    return false;
}
