#ifndef CHALOS_H
#define CHALOS_H
#include <stddef.h>
#include <stdbool.h>

#define CH_CONFIG_URL "https://chalos.s3.us-east-2.amazonaws.com/config.json"
#define CH_LOCATIONS 8
#define CH_WINDOWS 4
#define CH_OPTIONS 32
#define CH_ITEMS 32
#define CH_LABEL 80
#define CH_URL 1024

typedef struct { int start, end; } ch_window;
typedef struct { size_t count; ch_window windows[CH_WINDOWS]; } ch_day;
typedef struct { char id[CH_LABEL], name[CH_LABEL]; ch_day days[7]; } ch_location;
typedef struct {
    char name[CH_LABEL], menu_url[CH_URL], checkout_url[CH_URL];
    size_t count;
    ch_location locations[CH_LOCATIONS];
} ch_config;
typedef struct { size_t count; char values[CH_OPTIONS][CH_LABEL]; } ch_options;
typedef struct {
    ch_options flavors, types, salsas, burrito_mods, sandwiches, sandwich_mods, coffees;
} ch_menu;

bool ch_parse_config(const char *json, ch_config *out);
bool ch_parse_menu(const char *json, ch_menu *out);
bool ch_parse_link(const char *json, char *out, size_t capacity);
/* Monday = 0, minutes since midnight in restaurant local time. */
bool ch_is_open(const ch_location *location, int weekday, int minute);

typedef enum { CH_EMPANADAS, CH_BURRITO, CH_SANDWICH, CH_COFFEE } ch_kind;
/* Zero-based option indices. choice selects type, sandwich version or coffee size.
   counts[i] is the number of empanadas of flavor i. */
typedef struct {
    ch_kind kind;
    size_t choice, salsa, mod_count, mods[CH_OPTIONS];
    unsigned counts[CH_OPTIONS];
} ch_item;
typedef struct {
    const ch_location *location;
    const ch_menu *menu;
    size_t count;
    ch_item items[CH_ITEMS];
} ch_cart;

bool ch_sandwich_modifier(const ch_menu *menu, size_t version, size_t modifier);
bool ch_cart_add(ch_cart *cart, const ch_item *item);
bool ch_cart_remove(ch_cart *cart, size_t index);
bool ch_menu_request(const ch_location *location, char *out, size_t capacity);
bool ch_checkout_request(const ch_cart *cart, char *out, size_t capacity);
#endif
