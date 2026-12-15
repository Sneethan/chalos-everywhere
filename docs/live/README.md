# Live Chalos responses

Captured 2026-12-15 around 01:36 UTC (Monday 14 December, 17:36 in San Francisco). These are original response bodies. Use them as offline test fixtures. Availability can change.

| Method and destination | Request body | Response | Bytes |
| --- | --- | --- | ---: |
| GET [S3 configuration](https://chalos.s3.us-east-2.amazonaws.com/config.json) | none | [config.json](config.json) | 2906 |
| POST to config’s `lambda_menu_url` | `{"location_id":"downtown"}` | [downtown.json](downtown.json), HTTP 200 | 457 |
| POST to config’s `lambda_menu_url` | `{"location_id":"taraval"}` | [taraval.json](taraval.json), HTTP 200 | 662 |

Both menu responses were `application/json`. Requests used the [CLI headers](../network.md). No checkout request was made. **Do not use this configuration as a sandbox.** It contains production URLs.

## What a port should display

Use the menu POST for choices. The config includes an additional `menus` catalog that the CLI ignores. Comparing that catalog with the snapshots shows why.

| Location | Empanada flavors returned / configured | Burritos returned | Coffee omitted from response |
| --- | --- | --- | --- |
| Downtown (Mission and 1st) | 4 / 11 | bacon, sausage | Cold Brew - 16oz |
| Taraval and 33rd | 16 / 16 | regular, sausage | Cold Brew - 12oz |

Both have classic sandwiches. Only Taraval lists spicy slaw. Sandwich modifiers come as one list per category, with no per-version mapping. Downtown omits `no aioli` even though the CLI offers it. Neither list includes the CLI’s `no slaw` or `no sauce`. Checkout acceptance of these choices is unknown.

Downtown lists Monday–Friday 08:00–18:00. Taraval lists Monday–Friday 08:00–15:00 and Saturday 09:00–16:00. All remaining days are empty. We requested both menus directly. Taraval returned a menu outside its listed hours, so a successful menu response alone cannot establish that ordering is open.
