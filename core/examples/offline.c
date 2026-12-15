/* Fixture-only example. Writes two JSON request bodies to stdout. */
#include "chalos.h"
#include <stdio.h>
#include <string.h>

/* Keep these buffers off small device stacks. */
static ch_config config;
static ch_menu menu;
static ch_cart cart;
static char buffer[8192];

static bool load(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    size_t n = fread(buffer, 1, sizeof buffer, file);
    bool ok = !ferror(file) && n < sizeof buffer && !memchr(buffer, 0, n);
    fclose(file);
    if (ok) buffer[n] = 0;
    return ok;
}

static bool run(const char *id)
{
    const char *path;
    if (!strcmp(id, "downtown")) path = "docs/live/downtown.json";
    else if (!strcmp(id, "taraval")) path = "docs/live/taraval.json";
    else return false;

    if (!load("docs/live/config.json") || !ch_parse_config(buffer, &config))
        return false;
    for (size_t i = 0; i < config.count; ++i)
        if (!strcmp(config.locations[i].id, id))
            cart.location = &config.locations[i];

    /* Monday at 10:00 local time, independent of the computer's clock. */
    if (!cart.location || !ch_is_open(cart.location, 0, 600) ||
        !ch_menu_request(cart.location, buffer, sizeof buffer)) return false;
    puts(buffer);

    if (!load(path) || !ch_parse_menu(buffer, &menu)) return false;
    cart.menu = &menu;
    const ch_item order[] = {
        {.kind = CH_EMPANADAS, .counts = {2, 1}},
        {.kind = CH_BURRITO, .choice = 0, .salsa = 1, .mod_count = 2, .mods = {2, 0}},
        {.kind = CH_SANDWICH, .choice = 0, .mod_count = 1, .mods = {1}},
        {.kind = CH_COFFEE, .choice = 2}
    };
    for (size_t i = 0; i < sizeof order / sizeof order[0]; ++i)
        if (!ch_cart_add(&cart, &order[i])) return false;
    if (!ch_checkout_request(&cart, buffer, sizeof buffer)) return false;
    puts(buffer);
    return true;
}

int main(int argc, char **argv)
{
    if (argc == 2 && run(argv[1])) return 0;
    fputs("Expected downtown or taraval and valid fixtures in docs/live.\n", stderr);
    return 1;
}
