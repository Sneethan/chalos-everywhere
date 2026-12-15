# Portable C core

The library turns JSON into locations and menu choices, checks opening hours, builds carts, writes request bodies and extracts a checkout link. It has no HTTP client, built-in clock, UI or QR renderer. The device owns those pieces. The [offline example](../core/examples/offline.c) uses files in place of HTTP and prints JSON to the terminal.

## Build and verify

Run from the project root with Make and a C99 compiler.

| Command | Result |
| --- | --- |
| `make` | Builds `build/libchalos.a` |
| `make demo` | Prints two request bodies per location using the [captured data](live/README.md) |
| `make test-c` | Runs the JSON, response and cart unit tests offline |
| `make test` | Also compares both locations with the original Python CLI. Requires Python 3 and the [local upstream checkout](README.md#run-the-reference-client-offline) |
| `make sanitize` | Rebuilds and runs the suite with AddressSanitizer and UndefinedBehaviorSanitizer on a supporting host |

For a device toolchain, compile `core/src/json.c`, `responses.c` and `cart.c` together with `core/include` on the include path. Include [chalos.h](../core/include/chalos.h) in the application. The library needs no third-party dependencies. Build for the target architecture before linking.

## One coffee, end to end

This example takes two already downloaded documents, a selected location index, and the restaurant's local time. It produces a checkout body in caller storage. The caller must ensure the menu belongs to that location.

```c
#include "chalos.h"

static ch_config config;
static ch_menu menu;
static ch_cart cart;

bool first_coffee(const char *config_json, const char *menu_json,
                  size_t index, int day, int minute, char *body, size_t capacity)
{
    if (!ch_parse_config(config_json, &config) || index >= config.count)
        return false;
    const ch_location *loc = &config.locations[index];
    if (!ch_is_open(loc, day, minute) || !ch_parse_menu(menu_json, &menu))
        return false;
    cart = (ch_cart){.location = loc, .menu = &menu};
    ch_item coffee = {.kind = CH_COFFEE, .choice = 0};
    return ch_cart_add(&cart, &coffee) &&
           ch_checkout_request(&cart, body, capacity);
}
```

Only use the output on success. With the captured Downtown menu, the first coffee is `Drip 12oz`. A menu without coffee causes the add to fail. The static storage here supports one session at a time.

## Device integration

1. Retrieve `CH_CONFIG_URL` and call `ch_parse_config`. Display `locations[i].name`. The parser ignores the embedded `menus` catalog.
2. Call `ch_is_open` with Monday = 0 through Sunday = 6 and minute 0–1439. Supply San Francisco wall time from the platform. The core handles inclusive minutes and checks yesterday’s overnight windows. Python uses fixed UTC−8 and misses the overnight carry. The live config gives no timezone identifier.
3. Call `ch_menu_request` for the chosen location. The device can POST that body to `config.menu_url` using the [HTTP conventions](network.md#http-conventions). Parse the result with `ch_parse_menu`. Disable choices with empty required lists. An empty object yields an empty menu.
4. Create a zero-initialized cart with pointers to the selected location and menu. Keep both alive and unchanged until the cart is discarded. **Start a fresh cart when switching locations or refreshing a menu.** Indices can silently change meaning. For example, coffee index 2 selects a 12oz cold brew Downtown and a 16oz cold brew at Taraval in these snapshots.
5. Use `ch_cart_add` to copy each valid item. Remove a zero-based line with `ch_cart_remove`. Remaining lines retain their order. Review the cart before calling `ch_checkout_request`, which rechecks all lines and rejects empty carts. This function only writes JSON.
6. For a future payment flow, require explicit confirmation before transmitting a cart. Use `ch_parse_link` on a successful response and validate the destination before displaying a QR code. The parser checks basic HTTPS syntax. The platform must enforce host trust, redirects and certificate validation. A timeout leaves the outcome unknown. Avoid automatic repeats.

### Item fields

Zero-initialize every `ch_item`. All indices are zero-based. Read labels from `menu.<list>.values[i]` for `i < menu.<list>.count`.

| Kind | Selection | Modifiers |
| --- | --- | --- |
| `CH_EMPANADAS` | `counts[i]` for each entry in `flavors`. Total must be 1, 3, 6 or 13 | None |
| `CH_BURRITO` | `choice` in `types`, `salsa` in `salsas` | Indices into `burrito_mods` |
| `CH_SANDWICH` | `choice` in `sandwiches` | Indices into `sandwich_mods` |
| `CH_COFFEE` | `choice` in `coffees` | None |

Store modifier indices in `mods` in selection order and set `mod_count` to the number selected. Duplicate selections fail. Repeat non-empanada lines for additional units. For `spicy slaw`, the core accepts only returned options named `add avocado`, `add fried egg` or `add cheese (swiss)`. This conservative rule uses the overlap with the CLI’s additions. The service does not describe per-version compatibility. The synthetic [Python example](example.json) uses an unlisted `no sauce` option, so use the live fixtures for cross-client comparisons.

## Storage and errors

All public operations return `bool`. Discard output on failure, including partially parsed structures. Keep input and output separate. The core uses caller-owned storage and no heap allocation. On the development arm64 Mac, config, menu and cart occupy 5,656, 17,976 and 13,336 bytes respectively, before I/O buffers and stack. Measure `sizeof` on each target and keep large objects off small stacks.

- Limits are 8 locations, 4 windows per weekday, 32 entries per option list and 32 cart lines. Labels hold 79 UTF-8 bytes and config URLs hold 1,023 bytes plus the terminator. Oversized fields fail. The link buffer size is caller-selected.
- Bound incoming HTTP bodies, reject embedded zero bytes and append a NUL before parsing. The parser accepts up to 16 nested containers, rejects invalid UTF-8 and escaped NUL, and uses the first matching JSON key. Weekday keys must be lowercase. Duplicate location IDs and duplicate labels within a list fail.
- Output capacities include the terminating NUL. The example's 8 KiB buffer fits these fixtures. Larger carts with long or escaped labels may need more space. Send only the bytes before the NUL.

The [comparison test](../core/tests/parity.py) checks parsed request objects for the same four-item selections in both clients. It intercepts Python HTTP and browser operations and uses a fake checkout response. No live checkout, payment or hardware behavior is covered.
