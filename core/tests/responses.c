#include "chalos.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const char *read_file(const char *path)
{
    static char buffer[8192];
    FILE *file = fopen(path, "rb");
    assert(file);
    size_t size = fread(buffer, 1, sizeof buffer, file);
    assert(!ferror(file) && size < sizeof buffer);
    fclose(file);
    buffer[size] = 0;
    return buffer;
}

static void check_config(void)
{
    ch_config cfg;
    assert(ch_parse_config(read_file("docs/live/config.json"), &cfg));
    assert(cfg.count == 2 && !strcmp(cfg.name, "Chalos"));
    assert(!strcmp(cfg.locations[0].id, "downtown"));
    assert(!strcmp(cfg.locations[1].id, "taraval"));
    assert(strcmp(cfg.menu_url, cfg.checkout_url));
    assert(ch_is_open(&cfg.locations[0], 0, 8 * 60));
    assert(ch_is_open(&cfg.locations[0], 4, 18 * 60));
    assert(!ch_is_open(&cfg.locations[0], 5, 10 * 60));
    assert(ch_is_open(&cfg.locations[1], 5, 10 * 60));
    assert(!ch_is_open(&cfg.locations[1], 0, 17 * 60));
    assert(!ch_is_open(&cfg.locations[0], -1, 600));
    assert(!ch_is_open(&cfg.locations[0], 0, 1440));

    const char *overnight =
        "{\"restaurant_name\":\"Demo\",\"locations\":[{\"id\":\"a\",\"name\":\"A\"}],"
        "\"lambda_menu_url\":\"https://menu.invalid\","
        "\"lambda_checkout_url\":\"https://cart.invalid\","
        "\"open_hours\":{\"a\":{\"sunday\":[{\"open\":\"23:00\",\"close\":\"01:00\"}]}}}";
    assert(ch_parse_config(overnight, &cfg));
    assert(ch_is_open(cfg.locations, 6, 23 * 60));
    assert(!ch_is_open(cfg.locations, 6, 10));
    assert(ch_is_open(cfg.locations, 0, 60));
    assert(!ch_is_open(cfg.locations, 0, 61));
    char malformed[512];
    strcpy(malformed, overnight);
    memcpy(strstr(malformed, "23:00"), "24:00", 5);
    assert(!ch_parse_config(malformed, &cfg));
    assert(!ch_parse_config("{}", &cfg));
}

static void check_menus(void)
{
    static ch_menu menu;
    assert(ch_parse_menu(read_file("docs/live/downtown.json"), &menu));
    assert(menu.flavors.count == 4 && menu.types.count == 2);
    assert(!strcmp(menu.types.values[0], "bacon"));
    assert(menu.sandwiches.count == 1 && menu.sandwich_mods.count == 6);
    assert(menu.coffees.count == 3 && menu.salsas.count == 2);
    assert(menu.burrito_mods.count == 4);
    assert(ch_parse_menu(read_file("docs/live/taraval.json"), &menu));
    assert(menu.flavors.count == 16 && menu.sandwiches.count == 2);
    assert(!strcmp(menu.coffees.values[2], "Cold Brew - 16oz"));
    assert(ch_parse_menu("{\"coffee\":{\"versions\":[\"Small\"]}}", &menu));
    assert(menu.coffees.count == 1 && !menu.types.count && !menu.sandwiches.count);
    assert(ch_parse_menu("{}", &menu) && !menu.coffees.count);
    assert(!ch_parse_menu("[]", &menu));
    assert(!ch_parse_menu("{\"coffee\":null}", &menu));
    assert(!ch_parse_menu("{\"coffee\":{\"versions\":[42]}}", &menu));
    assert(!ch_parse_menu("{\"coffee\":{\"versions\":[\"X\",\"X\"]}}", &menu));
}

int main(void)
{
    check_config();
    check_menus();
    char link[128];
    const char *body = "{\"checkout_url\":\"https://pay.invalid/?x=1&y=2\"}";
    assert(ch_parse_link(body, link, sizeof link));
    assert(!strcmp(link, "https://pay.invalid/?x=1&y=2"));
    assert(!ch_parse_link(body, link, strlen(link)) && !link[0]);
    assert(!ch_parse_link("{}", link, sizeof link));
    assert(!ch_parse_link("{\"checkout_url\":\"http://pay.invalid\"}", link, sizeof link));
    assert(!ch_parse_link("{\"checkout_url\":\"https:///abc\"}", link, sizeof link));
    puts("Response tests passed");
    return 0;
}
