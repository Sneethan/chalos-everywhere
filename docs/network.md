# Ordering protocol

[Overview and offline replay](README.md) · [Example bodies](example.json)

This describes what the Python client sends and reads at commit `1c64922`. Field requirements below reflect client behavior. Server validation and error schemas are unknown.

See the [live captures](live/README.md) for the actual endpoints, additional `menus` field and differences between configured and returned options.

## HTTP conventions

The [HTTP helpers](https://github.com/Schallerwf/chalos/blob/1c64922f80dc3a7f4ebe65e61a066ef38d3ea46e/chalos/chalos.py#L151-L175) pass a 10-second timeout to each urllib call. Both set `User-Agent: chalos-cli/0.1`. POST adds `Content-Type: application/json` and `Accept: application/json` and sends UTF-8 JSON. The code supplies no API key, authorization header, session cookie or idempotency key.

The client reads each whole response, decodes the declared charset with UTF-8 as fallback, then parses JSON. Blank POST responses become `{}`. A blank GET fails parsing. There is no application retry loop around HTTP requests. A device port should bound response sizes and validate the JSON shape before rendering it.

## 1. Configuration and local hours

[Startup and location selection](https://github.com/Schallerwf/chalos/blob/1c64922f80dc3a7f4ebe65e61a066ef38d3ea46e/chalos/chalos.py#L356-L428) use a bodyless GET to `https://chalos.s3.us-east-2.amazonaws.com/config.json`. The flag `--configOverride PATH` replaces only this GET with a UTF-8 file read. **The two POSTs still run** if the user proceeds. The flag `--fast` affects animation only.

| Config key | Interpretation |
| --- | --- |
| `restaurant_name` | Required name string |
| `ascii_logo` | Optional artwork. Startup uses the built-in logo before loading config |
| `locations` | Array of objects with `id` and `name`. Display the name and send the ID verbatim. The Python constructor rejects extra location fields |
| `open_hours` | Location ID → weekday → array of windows such as `[{"open":"08:00","close":"14:00"}]` |
| `lambda_menu_url`, `lambda_checkout_url` | Complete request destinations. Read them afresh from config without appending paths |

The [hours check](https://github.com/Schallerwf/chalos/blob/1c64922f80dc3a7f4ebe65e61a066ef38d3ea46e/chalos/chalos.py#L48-L81) uses fixed UTC−8, lowercases weekday names and includes both endpoints. Missing hours for the selected location or day mean closed. A close earlier than open moves forward one day, but the check only examines today's entries. A Monday 22:00–02:00 window alone will miss Tuesday 01:00. The fixed offset can also disagree with San Francisco daylight time. Confirm intended local hours before changing these rules. The CLI checks once before fetching the menu.

## 2. Location menu

[Menu request and dispatch](https://github.com/Schallerwf/chalos/blob/1c64922f80dc3a7f4ebe65e61a066ef38d3ea46e/chalos/chalos.py#L430-L466) POST only `{"location_id":"demo-01"}` to the configured menu URL. Substitute the selected ID. The response is a top-level object keyed by category. The CLI offers known keys that are present and ignores unknown categories. It does not refresh during cart editing.

### Turning menu options into cart lines

The [four selection functions](https://github.com/Schallerwf/chalos/blob/1c64922f80dc3a7f4ebe65e61a066ef38d3ea46e/chalos/chalos.py#L257-L325) use option text as data. Keep the original strings even when translating labels or shortening them on screen.

| Category and outgoing `kind` | Menu string arrays | Outgoing `details` | Numeric `qty` |
| --- | --- | --- | --- |
| `empanadas` | `flavors` | `{"flavors":{"Beef":2,"Spinach":1}}` | 1, 3, 6 or 13. Positive counts must sum to this total. Omit unpicked flavors |
| `breakfast_burrito` | `types`, `salsas`, `modifiers` | `{"type":"regular","salsa":"mild","modifiers":[]}` | 1 |
| `chicken_sandwich` | `versions` | `{"version":"spicy slaw","modifiers":["no sauce"]}` | 1 |
| `coffee` | `versions` | `{"size":"Large"}` | 1 |

Missing or empty flavors or coffee versions prevent adding the item. Burrito and sandwich defaults apply only to absent keys. Empty required choice arrays can trap the CLI in a prompt loop. A port should disable those items.

- Burrito defaults are `regular`, `bacon`, `sausage` for types, `mild`, `spicy` for salsas and `avocado`, `sour cream`, `no cheese`, `no pico` for modifiers.
- Sandwich versions default to `classic` and `spicy`. Only exact `spicy slaw` offers `no slaw` and `no sauce`. Every other version offers `no lettuce`, `no tomatoes`, `no onions` and `no aioli`. Both lists also include `add avocado`, `add fried egg` and `add cheese (swiss)`. These lists are hardcoded.
- Modifier selections keep first-pick order, remove duplicates and use an empty array when skipped.

## 3. Checkout and handoff

[Cart serialization](https://github.com/Schallerwf/chalos/blob/1c64922f80dc3a7f4ebe65e61a066ef38d3ea46e/chalos/chalos.py#L222-L246) preserves insertion order and separate repeated lines. Adding, viewing and removing items are local. Selecting checkout sends one POST to the configured checkout URL. A minimal coffee example follows.

```json
{
  "location_id": "demo-01",
  "items": [
    {"kind": "coffee", "qty": 1, "details": {"size": "Large"}}
  ]
}
```

The CLI allows an empty cart through. A port should require at least one line. No prices, Square IDs, payment details or pickup time appear in the request.

[Checkout handling](https://github.com/Schallerwf/chalos/blob/1c64922f80dc3a7f4ebe65e61a066ef38d3ea46e/chalos/chalos.py#L467-L486) reads a top-level `checkout_url`, prints it, asks the browser to open it and exits without checking browser success or polling payment status. A port should validate HTTPS destinations before use, preserve the complete link and keep it out of diagnostic logs.

| Condition | CLI outcome |
| --- | --- |
| Config read or fetch failure, missing required key, or menu request failure | Prints error and exits with status 1 |
| Location closed | Exits with status 0 before menu fetch |
| Empty menu object | No products offered. Cart, checkout and exit remain available |
| Checkout request error, blank body or missing/empty link | Returns to menu with cart intact |
| Unexpected JSON types | Some cause uncaught errors. No general schema validation |

A timeout leaves the server outcome unknown. Keep the cart and tell the user the link could not be confirmed. The repository gives no guarantee that repeating the POST is safe.

### Live link verification on 15 December 2026 UTC

One host-side request using the 3DS port’s C transport submitted a single `Drip 12oz` coffee for `downtown`. The configured checkout endpoint returned HTTP 200 and a 30-character Square URL in `checkout_url`. An independent decoder recovered the exact URL from the 400 × 240 QR framebuffer. The link was neither opened nor paid. The production token is omitted. The [3DS confirmation flow](3ds.md#square-checkout) uses the same request and QR code paths. Merchant-side processing, link expiry and payment status were not verified.
