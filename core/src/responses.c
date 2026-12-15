#include "chalos.h"
#include "json.h"
#include <string.h>

/* Only process a validated document. No caller buffer is retained.
 * Parse directly into caller storage to avoid a second menu on the stack.
 * Discard the entire result on false. */
static bool document(const char *json)
{
    return json && j_valid(json) && j_object(json);
}

static bool label(const char *value, char *out)
{
    return value && j_string(value, out, CH_LABEL) && out[0] != 0;
}

/* Check scheme and basic authority shape. Host trust, certificate validation
 * and redirect handling remain the transport's responsibility. */
static bool url(const char *value, char *out, size_t cap)
{
    if (!value || !j_string(value, out, cap) || strncmp(out, "https://", 8))
        return false;
    size_t n = strcspn(out + 8, "/?#");
    if (!n || memchr(out + 8, '@', n) || out[8] == ':')
        return false;
    for (const unsigned char *p = (const unsigned char *)out; *p; ++p)
        if (*p <= 32 || *p == 127 || *p == '\\')
            return false;
    return true;
}

bool ch_parse_link(const char *json, char *out, size_t capacity)
{
    if (!out || !capacity)
        return false;
    if (document(json) && url(j_get(json, "checkout_url"), out, capacity))
        return true;
    out[0] = 0;
    return false;
}

static bool parse_clock(const char *value, int *minutes)
{
    char s[6];
    if (!value || !j_string(value, s, sizeof s) || strlen(s) != 5 || s[2] != ':')
        return false;
    for (int i = 0; i < 5; ++i)
        if (i != 2 && (s[i] < '0' || s[i] > '9'))
            return false;
    int hour = (s[0] - '0') * 10 + s[1] - '0';
    int minute = (s[3] - '0') * 10 + s[4] - '0';
    if (hour >= 24 || minute >= 60)
        return false;
    *minutes = hour * 60 + minute;
    return true;
}

static bool parse_days(const char *hours, ch_location *loc)
{
    static const char *const names[] = {
        "monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday"
    };
    if (!hours)
        return true; /* No hours for this location means closed. */
    if (!j_object(hours))
        return false;
    for (size_t d = 0; d < 7; ++d) {
        const char *windows = j_get(hours, names[d]);
        if (!windows)
            continue;
        int count = j_count(windows);
        if (count < 0 || count > CH_WINDOWS)
            return false;
        ch_day *day = &loc->days[d];
        day->count = (size_t)count;
        for (size_t i = 0; i < day->count; ++i) {
            const char *v = j_at(windows, i);
            ch_window *w = &day->windows[i];
            if (!j_object(v) || !parse_clock(j_get(v, "open"), &w->start) ||
                !parse_clock(j_get(v, "close"), &w->end))
                return false;
        }
    }
    return true;
}

bool ch_parse_config(const char *json, ch_config *out)
{
    if (!out || !document(json))
        return false;
    memset(out, 0, sizeof *out);
    const char *locations = j_get(json, "locations");
    const char *hours = j_get(json, "open_hours");
    if (!locations || !hours || !j_object(hours) ||
        !label(j_get(json, "restaurant_name"), out->name) ||
        !url(j_get(json, "lambda_menu_url"), out->menu_url, CH_URL) ||
        !url(j_get(json, "lambda_checkout_url"), out->checkout_url, CH_URL))
        return false;
    int n = j_count(locations);
    if (n < 1 || n > CH_LOCATIONS)
        return false;
    for (int i = 0; i < n; ++i) {
        const char *entry = j_at(locations, (size_t)i);
        ch_location *loc = &out->locations[i];
        if (!j_object(entry) || !label(j_get(entry, "id"), loc->id) ||
            !label(j_get(entry, "name"), loc->name) ||
            !parse_days(j_get(hours, loc->id), loc))
            return false;
        for (int k = 0; k < i; ++k)
            if (!strcmp(loc->id, out->locations[k].id))
                return false;
    }
    out->count = (size_t)n;
    return true;
}

/* Inclusive endpoints at minute resolution, including yesterday's overnight
 * window. The caller supplies restaurant wall time, independent of device TZ. */
bool ch_is_open(const ch_location *location, int weekday, int minute)
{
    if (!location || weekday < 0 || weekday >= 7 || minute < 0 || minute >= 1440)
        return false;
    for (int prev = 0; prev <= 1; ++prev) {
        const ch_day *day = &location->days[(weekday + 7 - prev) % 7];
        if (day->count > CH_WINDOWS)
            return false;
        for (size_t i = 0; i < day->count; ++i) {
            const ch_window *w = &day->windows[i];
            bool overnight = w->end < w->start;
            if (prev ? (overnight && minute <= w->end)
                     : (minute >= w->start && (overnight || minute <= w->end)))
                return true;
        }
    }
    return false;
}

/* Missing categories or option lists stay empty. Never invent a fallback
 * choice that might be unavailable at the selected location. */
static bool options(const char *category, const char *key, ch_options *out)
{
    if (!category)
        return true;
    if (!j_object(category))
        return false;
    const char *array = j_get(category, key);
    if (!array)
        return true;
    int n = j_count(array);
    if (n < 0 || n > CH_OPTIONS)
        return false;
    for (int i = 0; i < n; ++i) {
        if (!label(j_at(array, (size_t)i), out->values[i]))
            return false;
        for (int k = 0; k < i; ++k)
            if (!strcmp(out->values[i], out->values[k]))
                return false;
    }
    out->count = (size_t)n;
    return true;
}

bool ch_parse_menu(const char *json, ch_menu *out)
{
    if (!out || !document(json))
        return false;
    memset(out, 0, sizeof *out);
    const char *burrito = j_get(json, "breakfast_burrito");
    const char *sandwich = j_get(json, "chicken_sandwich");
    return options(j_get(json, "empanadas"), "flavors", &out->flavors) &&
           options(burrito, "types", &out->types) &&
           options(burrito, "salsas", &out->salsas) &&
           options(burrito, "modifiers", &out->burrito_mods) &&
           options(sandwich, "versions", &out->sandwiches) &&
           options(sandwich, "modifiers", &out->sandwich_mods) &&
           options(j_get(json, "coffee"), "versions", &out->coffees);
}
