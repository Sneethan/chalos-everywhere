#include "../src/json.h"
#include <assert.h>
#include <string.h>

int main(void)
{
    const char *doc = "\r{ \"a\": {\"ab\":0}, \"\\u0061b\" : [ true, false,"
                      "null, -0.4E+5, {}, [], \"\\u00e9\\u20ac\\ud83d\\ude03\"] }\n";
    assert(j_valid(doc) && j_object(doc));
    const char *arr = j_get(doc, "ab");
    assert(j_count(arr) == 7 && !j_at(arr, 7));
    assert(j_object(j_at(arr, 4)) && j_count(j_at(arr, 5)) == 0);
    assert(j_count(doc) == -1 && !j_get(doc, "") && !j_get(NULL, "x"));
    assert(!j_valid(NULL) && !j_at(NULL, 0) && !j_object(NULL));
    char buf[10];
    const char *s = j_at(arr, 6);
    assert(j_string(s, buf, sizeof buf));
    assert(strcmp(buf, "\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x83") == 0);
    assert(j_valid("\"\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x83\""));
    assert(!j_string(s, buf, 9) && !*buf);
    assert(!j_string(s, buf, 0) && !j_string(NULL, buf, sizeof buf));
    assert(j_string(" \"\\b\\f\\n\\r\\t\\\"\\\\\\/\"", buf, sizeof buf));
    assert(!strcmp(buf, "\b\f\n\r\t\"\\/"));
    assert(j_valid("[[[[[[[[[[[[[[[[]]]]]]]]]]]]]]]]"));
    const char *bad[] = {
        "", " ", "nul", "false0", "true true", "-", "+1", ".1", "01", "0.",
        "1e", "1.0e-", "{", "{x:1}", "{\"a\"}", "{\"a\":1,}", "[1,]", "[,]",
        "\"\t\"", "\"\\q\"", "\"\\", "\"\\u", "\"\\u0000\"", "\"\\ud800\"",
        "\"\\ud800\\ud800\"", "\"\\udfff\"", "\"\x80\"", "\"\xc0\x80\"",
        "\"\xe0\x80\x80\"", "\"\xed\xa0\x80\"", "\"\xf4\x90\x80\x80\"",
        "\"\xf0\x9f", "[[[[[[[[[[[[[[[[[]]]]]]]]]]]]]]]]]"
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        assert(!j_valid(bad[i]));
    return 0;
}
