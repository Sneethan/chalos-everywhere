#ifndef CH_JSON_H
#define CH_JSON_H
#include <stdbool.h>
#include <stddef.h>
/* Validated JSON values as pointers into NUL-terminated input. */
bool j_valid(const char *json);
bool j_object(const char *value);
const char *j_get(const char *object, const char *key);
int j_count(const char *array); /* -1 if not array */
const char *j_at(const char *array, size_t index);
bool j_string(const char *value, char *out, size_t capacity);
#endif
