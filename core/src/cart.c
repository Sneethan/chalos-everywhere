#include "chalos.h"
#include <string.h>

/* A NULL writer is a dry run for cart insertion. Reserve the terminator
   throughout so even an exact fit has a trailing NUL. */
typedef struct {
    char *next;
    size_t left;
    bool failed;
} writer;

static void byte(writer *w, char c)
{
    if (!w) return;
    if (w->left <= 1) {
        w->failed = true;
        return;
    }
    *w->next++ = c;
    --w->left;
}

static void literal(writer *w, const char *s)
{
    if (w) while (*s) byte(w, *s++);
}

static void number(writer *w, unsigned n)
{
    /* All counts and totals are between 1 and 13. */
    if (n >= 10) byte(w, '1');
    byte(w, (char)('0' + n % 10));
}

/* Parsed labels are UTF-8. Preserve non-ASCII bytes, including in keys. */
static void quoted(writer *w, const char *s)
{
    static const char hex[] = "0123456789abcdef";
    if (!w) return;
    byte(w, '"');
    for (; *s; ++s) {
        unsigned char c = (unsigned char)*s;
        if (c < 32) {
            literal(w, "\\u00");
            byte(w, hex[c >> 4]);
            byte(w, hex[c & 15]);
        } else {
            if (c == '"' || c == '\\') byte(w, '\\');
            byte(w, *s);
        }
    }
    byte(w, '"');
}

static bool label(const char *s)
{
    return s[0] && memchr(s, 0, CH_LABEL) != NULL;
}

static bool option(const ch_options *list, size_t i)
{
    return list->count <= CH_OPTIONS && i < list->count && label(list->values[i]);
}

static bool empanadas(writer *w, const ch_options *flavors, const ch_item *item)
{
    unsigned total = 0;
    if (item->mod_count) return false;
    literal(w, "{\"kind\":\"empanadas\",\"details\":{\"flavors\":{");
    for (size_t i = 0; i < CH_OPTIONS; ++i) {
        unsigned n = item->counts[i];
        if (!n) continue;
        if (n > 13 - total || !option(flavors, i)) return false;
        for (size_t j = 0; j < i; ++j)
            if (item->counts[j] && !strcmp(flavors->values[i], flavors->values[j]))
                return false; /* duplicate JSON key */
        if (total) byte(w, ',');
        quoted(w, flavors->values[i]);
        byte(w, ':');
        number(w, n);
        total += n;
    }
    if (total != 1 && total != 3 && total != 6 && total != 13) return false;
    literal(w, "}},\"qty\":");
    number(w, total);
    byte(w, '}');
    return true;
}

bool ch_sandwich_modifier(const ch_menu *menu, size_t version, size_t modifier)
{
    if (!menu || !option(&menu->sandwiches, version) ||
        !option(&menu->sandwich_mods, modifier)) return false;
    const char *name = menu->sandwich_mods.values[modifier];
    return strcmp(menu->sandwiches.values[version], "spicy slaw") ||
           !strcmp(name, "add avocado") || !strcmp(name, "add fried egg") ||
           !strcmp(name, "add cheese (swiss)");
}

static bool modifiers(writer *w, const ch_options *list, const ch_item *item, const ch_menu *sandwich)
{
    if (item->mod_count > CH_OPTIONS) return false;
    literal(w, ",\"modifiers\":[");
    for (size_t i = 0; i < item->mod_count; ++i) {
        size_t index = item->mods[i];
        if (!option(list, index)) return false;
        const char *name = list->values[index];
        if (sandwich && !ch_sandwich_modifier(sandwich, item->choice, index)) return false;
        for (size_t j = 0; j < i; ++j)
            if (!strcmp(name, list->values[item->mods[j]])) return false;
        if (i) byte(w, ',');
        quoted(w, name);
    }
    byte(w, ']');
    return true;
}

static bool line(writer *w, const ch_menu *menu, const ch_item *item)
{
    size_t i = item->choice;
    switch (item->kind) {
    case CH_EMPANADAS:
        return empanadas(w, &menu->flavors, item);
    case CH_COFFEE:
        if (item->mod_count || !option(&menu->coffees, i)) return false;
        literal(w, "{\"kind\":\"coffee\",\"qty\":1,\"details\":{\"size\":");
        quoted(w, menu->coffees.values[i]);
        break;
    case CH_BURRITO:
        if (!option(&menu->types, i) || !option(&menu->salsas, item->salsa)) return false;
        literal(w, "{\"kind\":\"breakfast_burrito\",\"qty\":1,\"details\":{\"type\":");
        quoted(w, menu->types.values[i]);
        literal(w, ",\"salsa\":");
        quoted(w, menu->salsas.values[item->salsa]);
        if (!modifiers(w, &menu->burrito_mods, item, NULL)) return false;
        break;
    case CH_SANDWICH:
        if (!option(&menu->sandwiches, i)) return false;
        literal(w, "{\"kind\":\"chicken_sandwich\",\"qty\":1,\"details\":{\"version\":");
        quoted(w, menu->sandwiches.values[i]);
        if (!modifiers(w, &menu->sandwich_mods, item, menu)) return false;
        break;
    default:
        return false;
    }
    literal(w, "}}");
    return true;
}

bool ch_cart_add(ch_cart *cart, const ch_item *item)
{
    if (!cart || !item || !cart->menu || !cart->location || !label(cart->location->id)
        || cart->count >= CH_ITEMS || !line(NULL, cart->menu, item)) return false;
    cart->items[cart->count++] = *item;
    return true;
}

bool ch_cart_remove(ch_cart *cart, size_t index)
{
    if (!cart || cart->count > CH_ITEMS || index >= cart->count) return false;
    for (size_t i = index + 1; i < cart->count; ++i)
        cart->items[i - 1] = cart->items[i];
    --cart->count;
    return true;
}

/* Never expose a partial request as a C string on failure. */
static bool request(const ch_location *location, const ch_cart *cart,
                    char *out, size_t capacity)
{
    if (!out || !capacity) return false;
    out[0] = 0;
    if (!location || !label(location->id)) return false;
    writer w = {out, capacity, false};
    literal(&w, "{\"location_id\":");
    quoted(&w, location->id);
    if (cart) {
        if (!cart->menu || !cart->count || cart->count > CH_ITEMS) goto fail;
        literal(&w, ",\"items\":[");
        for (size_t i = 0; i < cart->count; ++i) {
            if (i) byte(&w, ',');
            if (!line(&w, cart->menu, &cart->items[i]) || w.failed) goto fail;
        }
        byte(&w, ']');
    }
    byte(&w, '}');
    if (w.failed) goto fail;
    *w.next = 0;
    return true;
fail:
    out[0] = 0;
    return false;
}

bool ch_menu_request(const ch_location *location, char *out, size_t capacity)
{
    return request(location, NULL, out, capacity);
}

bool ch_checkout_request(const ch_cart *cart, char *out, size_t capacity)
{
    return request(cart ? cart->location : NULL, cart, out, capacity);
}
