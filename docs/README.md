# Chalos Everywhere

A device can build a cart locally and hand a checkout link to a phone. The Python client makes three HTTP requests on the successful path. Only the first URL is fixed. The client never talks directly to Square.

| Step | Device sends | Device keeps |
| --- | --- | --- |
| 1. Discover locations | GET `https://chalos.s3.us-east-2.amazonaws.com/config.json` | Locations, hours and both service URLs |
| 2. Select an open location | POST `{"location_id":"demo-01"}` to `lambda_menu_url` | Available categories and option strings |
| 3. Review and submit | POST the location ID and item list to `lambda_checkout_url` | The returned `checkout_url` for payment on another device |

See the [live configuration and both menu responses](live/README.md) for observed availability. See the [network reference](network.md) for every field, local rule and failure path. [example.json](example.json) contains a complete synthetic exchange. Each named section is a separate JSON body. The enclosing object is only for tests.

## Build the portable core

Run `make demo` to generate request bodies from both captured menus without a network connection. The [C integration guide](core.md) covers the API, storage limits and differences from Python.

## Run the reference client offline

From the Chalos Everywhere root, run `python3 -B docs/replay.py -v`. The [replay](replay.py) uses only the Python standard library. It supplies a fixed Monday clock, scripted selections and fake HTTP responses, and intercepts the browser launch. It checks the outgoing requests and URL handoff for a four-item order, a closed location and a missing checkout link.

The upstream checkout lives separately in `chalos/`. To reproduce it in a fresh workspace without that directory, run the following commands.

```sh
git clone https://github.com/Schallerwf/chalos.git chalos
git -C chalos checkout --detach 1c64922f80dc3a7f4ebe65e61a066ef38d3ea46e
```

## First device milestone

For a 3DS or another device with a small screen, test the whole interaction offline first.

1. Load the example config at Monday 10:00 UTC−8. Pick Demo Counter. At 17:00, the same selection should stop before the menu request.
2. Load the example menu. Start with one Large coffee. Compare the generated item with the last entry in `checkout_request.items`. The synthetic sandwich uses a CLI-only modifier. For a four-item comparison with the C core, use the live snapshots and `make test`. Compare parsed JSON, preserving array order and exact option strings.
3. Replace the browser launch with a locally rendered QR code. Scan it and compare the decoded text with the full example URL, including both query parameters. The example domain deliberately does not resolve. Label the screen “Scan to pay”. A link does not confirm payment.
4. Before live checkout, test certificate verification, clock accuracy, response sizes and memory use on hardware, beginning with the config GET. Check menu availability separately. Keep checkout behind explicit cart confirmation and avoid automatic resubmission after a timeout.

The [upstream README](https://github.com/Schallerwf/chalos/blob/1c64922f80dc3a7f4ebe65e61a066ef38d3ea46e/README.md) describes stock filtering and Square catalog mapping inside AWS Lambda. The repository contains only the client. The examples verify client behavior offline. The [3DS port](3ds.md#square-checkout) now supports live link generation. Payment and fulfillment remain untested.
