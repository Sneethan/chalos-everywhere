#include "chalos.h"
#include <assert.h>
#include <limits.h>
#include <string.h>

static ch_location location = {.id = "demo"};
static ch_menu menu = {
    .flavors = {2, {"beef", "corn"}},
    .coffees = {1, {"café"}},
    .types = {1, {"regular"}},
    .salsas = {1, {"mild"}},
    .burrito_mods = {2, {"avocado", "no cheese"}},
    .sandwiches = {2, {"classic", "spicy slaw"}},
    .sandwich_mods = {2, {"no lettuce", "add avocado"}}
};
static ch_cart cart = {.location = &location, .menu = &menu};

int main(void)
{
    char out[1024];
    strcpy(location.id, "a\"\\\n");
    assert(ch_menu_request(&location, out, sizeof out));
    assert(!strcmp(out, "{\"location_id\":\"a\\\"\\\\\\u000a\"}"));
    assert(!ch_menu_request(&location, out, strlen(out)));
    assert(!*out);
    strcpy(location.id, "demo");
    assert(!ch_checkout_request(&cart, out, sizeof out));

    ch_item emp = {.kind = CH_EMPANADAS, .counts = {2, 1}};
    ch_item burr = {.kind = CH_BURRITO, .mod_count = 2, .mods = {1, 0}};
    ch_item sand = {.kind = CH_SANDWICH, .choice = 1, .mod_count = 1, .mods = {1}};
    ch_item coffee = {.kind = CH_COFFEE};
    assert(ch_cart_add(&cart, &emp));
    assert(ch_cart_add(&cart, &burr));
    assert(ch_cart_add(&cart, &sand));
    assert(ch_cart_add(&cart, &coffee));
    assert(ch_checkout_request(&cart, out, sizeof out));
    const char expected[] =
        "{\"location_id\":\"demo\",\"items\":["
        "{\"kind\":\"empanadas\",\"details\":{\"flavors\":{\"beef\":2,\"corn\":1}},\"qty\":3},"
        "{\"kind\":\"breakfast_burrito\",\"qty\":1,\"details\":{\"type\":\"regular\","
        "\"salsa\":\"mild\",\"modifiers\":[\"no cheese\",\"avocado\"]}},"
        "{\"kind\":\"chicken_sandwich\",\"qty\":1,\"details\":{\"version\":\"spicy slaw\","
        "\"modifiers\":[\"add avocado\"]}},"
        "{\"kind\":\"coffee\",\"qty\":1,\"details\":{\"size\":\"café\"}}]}";
    assert(!strcmp(out, expected));
    for (size_t n = 1; n < sizeof expected; ++n) {
        out[n] = '!';
        assert(!ch_checkout_request(&cart, out, n));
        assert(!out[0] && out[n] == '!');
    }
    assert(ch_checkout_request(&cart, out, sizeof expected));
    assert(!strcmp(out, expected));

    assert(!ch_cart_remove(&cart, 4));
    assert(ch_cart_remove(&cart, 1));
    assert(cart.items[1].kind == CH_SANDWICH && cart.items[2].kind == CH_COFFEE);
    menu.coffees.count = 0;
    assert(!ch_checkout_request(&cart, out, sizeof out) && !out[0]);
    menu.coffees.count = 1;

    sand.mods[0] = 0;
    assert(!ch_cart_add(&cart, &sand));
    burr.mods[0] = 0;
    assert(!ch_cart_add(&cart, &burr));
    burr.mod_count = CH_OPTIONS + 1;
    assert(!ch_cart_add(&cart, &burr));
    emp.counts[0] = UINT_MAX;
    assert(!ch_cart_add(&cart, &emp));
    emp.counts[0] = 1;
    assert(!ch_cart_add(&cart, &emp));
    emp.counts[2] = 1;
    assert(!ch_cart_add(&cart, &emp));
    assert(cart.count == 3);
    emp.counts[2] = 0;
    emp.counts[0] = 12;
    assert(ch_cart_add(&cart, &emp));
    assert(ch_checkout_request(&cart, out, sizeof out));
    assert(strstr(out, "\"qty\":13"));
    while (cart.count < CH_ITEMS) assert(ch_cart_add(&cart, &coffee));
    assert(!ch_cart_add(&cart, &coffee));
    return 0;
}
