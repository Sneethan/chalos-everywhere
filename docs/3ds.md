# Chalos Everywhere for Nintendo 3DS

This homebrew app requires internet. It fetches the location list at startup and the current menu each time you select a location. Captured responses are only for host tests. Menu availability does not imply a location is open. **Create payment link sends a real cart to Chalos.** Payment takes place on your phone. The console cannot tell whether a link has been paid.

## Touch interface

![Food categories on the lower screen with the selected item on top](screens/menu.png)

[Pickup locations](screens/locations.png) · [Modifiers](screens/extras.png) · [Cart](screens/cart.png)

These images come from the actual RGB565 renderer using offline test data on the host. The app still requires live data. The layout draws on the four large category controls and side arrows in [Nintendo’s 3DS System Settings manual](https://www.nintendo.com/eu/media/downloads/support_1/nintendo_3ds_14/Nintendo3DS_OperationsManual_UK.pdf#page=41) and the orange eShop identity in the [Nintendo 3DS operations manual](https://csassets.nintendo.com/noaext/image/private/t_KA_PDF/CTR_ops_eng?_a=DATAg1AAZAA0#page=16).

Hold a location or category to preview it above. Release to choose it or drag away to cancel. Tap the side arrows for another page. Use the bottom controls to go back, undo a flavor, finish modifiers or view the cart. Tap a cart line to inspect it and use **Remove** to delete it. A brief delay on entering the confirmation screen keeps a double-tap from creating a payment link or clearing the cart.

## Run

For emulator testing, open `build/3ds/chalos.3dsx` directly in a compatible emulator with network access. The app uses the 3DS socket service and libcurl with mbedTLS. The emulator must support socket access and DNS and have an accurate clock for HTTPS.

On a 3DS already set up for homebrew, extract `build/chalos-3ds.zip` to the SD card root. Alternatively copy `build/3ds/chalos.3dsx` to `/3ds/chalos/chalos.3dsx`. Launch Chalos Everywhere from the Homebrew Launcher. The TLS root certificate and launcher metadata are embedded.

| Control | Action |
| --- | --- |
| D-pad up / down | Move through the grid or list. Left and right switch columns |
| A | Select, pick one flavor or toggle a modifier |
| B | Go back, undo the last flavor pick or dismiss the QR |
| X on menu | Review cart |
| Y on cart line | Remove that line immediately |
| SELECT on menu or cart | Switch location. Confirm before clearing a nonempty cart |
| START | Exit and discard this session |

Pick a pack size, then choose each empanada individually. The last pick adds the pack. For burritos and sandwiches, choose **Add to cart** below the modifiers. Select a coffee size to add it immediately. Repeat a selection for another serving.

## Square checkout

1. Press **X** on the menu and inspect each cart line on the top screen. Confirm the pickup location and hours. The app allows browsing and checkout requests outside listed hours.
2. Select **Square checkout** and press **A**. The confirmation screen defaults to **Return to cart**. Press **B** to cancel.
3. Select **Create payment link** and press **A** to send the cart. This can create a draft order. [Square’s API example](https://developer.squareup.com/reference/square/checkout-api/CreatePaymentLink) shows a draft associated with the link.
4. Scan the top screen with your phone. Verify the items, pickup details and final total on Square before paying. Use Square for payment confirmation.

Press **B** to return to the cart. **Show existing Square QR** reuses the same link within the session. Editing the cart or switching locations clears the local link. Older links may remain usable and still refer to the original cart. If the checkout request times out, the server may already have created a link. The app preserves your cart and never automatically resends checkout. A new confirmation can create another link.

## Build and test

Run from the repository root.

- `make 3ds-zip` builds with devkitPro's devkitARM, libctru and 3DS tools. Set `DEVKITPRO` first and install 3DS portlibs for curl, mbedTLS and zlib. Packaging uses Python 3.
- `make 3ds-docker` builds the same binary and ZIP using the pinned devkitPro image. The initial image download requires internet. Compilation runs with container networking disabled.
- `make test-3ds` runs the navigation and cart tests on the host, including both locations and QR generation. It writes the reconstructed 400 × 240 grayscale top screen to `build/qr.gray`. The full `make test` and `make sanitize` suites include this target.

## Network checks

The real requests serve as connectivity checks. A worker performs the [configuration GET, menu POST and confirmed checkout POST](network.md) one at a time. Each transfer uses a six-second connection timeout and ten-second overall timeout. Synchronous DNS may take longer. Exit waits for the worker to finish. The app verifies HTTPS with Amazon Root CA 1, disallows redirects and accepts only the known menu and checkout endpoints. An endpoint change requires reviewing the new URL in `network.c`.

1. Start with networking disabled. Expect a location-list error. Restore connectivity and press **A** to retry, or **START** to exit.
2. Disable networking after loading the location list. Choose a location. Expect a menu error. **B** returns to location selection. **A** retries the same menu.
3. Reconnect and choose either location. Browse the returned menu, add an available item and review the cart. No connection is required to edit an already loaded cart. Re-selecting a location always fetches its menu again.

The error screen identifies socket, DNS, connection, timeout, TLS, HTTP or response failures. If the host can connect but the emulator cannot, check guest network settings and the emulated clock. For a host-only comparison with libcurl installed, run `make build/check-live && build/check-live`. This explicitly calls the live configuration and each menu, never checkout.

## Renderer and assets

- [app.h](../ports/3ds/app.h) defines screens, actions and session data. Keep the initialized App at a stable address because the cart points into its menu and location arrays.
- [app.c](../ports/3ds/app.c) owns navigation and draft selections. The selected menu and cart use the [portable core](core.md). Both touch and physical controls feed this state machine. The confirmation step serializes the cart. [network.c](../ports/3ds/network.c) verifies the checkout endpoint and allows HTTPS links under `square.link/u/` or `checkout.square.site/`.
- [main.c](../ports/3ds/main.c) owns the network worker, input polling and display swaps.
- [ui.c](../ports/3ds/ui.c) renders the 400 × 240 and 320 × 240 screens. Each visible button registers its touch rectangle during layout. The host test runs this same code and writes seven paired RGB frames to `build/screens.rgb`.
- [qr.c](../ports/3ds/qr.c) renders whole QR modules with four modules of white space on each side. It uses the [Nayuki C encoder v1.8.0](https://github.com/nayuki/QR-Code-generator/tree/v1.8.0/c), vendored with its MIT license. The renderer caps symbols at version 10. A 30-character live URL passed a host framebuffer decode test. Longer links can exceed the encoder limit. Scanning on physical hardware remains untested.


### Replacing illustrations or type

The [art folder](../ports/3ds/art) contains [Rounded M+ 1c Bold](https://github.com/google/fonts/tree/main/ofl/mplusrounded1c) under SIL OFL 1.1 and [Microsoft Fluent Emoji 3D](https://github.com/microsoft/fluentui-emoji) under MIT. The illustrations are placeholders. A dumpling represents empanadas and the two neighborhood icons distinguish pickup locations. Neither depicts the restaurant’s actual products or storefronts.

Supply square transparent PNGs at 256 × 256 or larger, using the filenames in [pack_art.py](../ports/3ds/pack_art.py). Replace `rounded.ttf` with a licensed rounded font if desired and update the license notices. The atlas currently covers printable ASCII and uses a question mark for unsupported bytes. Generated assets are checked in. To rebuild them with Pillow installed, run `python3 ports/3ds/pack_art.py`, then `make test-ui` and `make 3ds-docker`. Check small labels and glyph alignment after replacing the font.
