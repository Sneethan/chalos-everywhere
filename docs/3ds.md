# Chalos Everywhere for Nintendo 3DS

This homebrew app requires internet. It fetches the location list at startup and the current menu each time you select a location. Captured responses are only for host tests. Menu availability does not imply a location is open. **Create payment link sends a real cart to Chalos.** Payment takes place on your phone. The console cannot tell whether a link has been paid.

## Touch interface

![Food categories on the lower screen with the selected item on top](screens/menu.png)

[Pickup locations](screens/locations.png) · [Modifiers](screens/extras.png) · [Cart](screens/cart.png) · [Checkout with a test QR](screens/checkout.png)

These images come from the actual RGB565 renderer using offline test data on the host. The app still requires live data. The [reference footage](https://youtu.be/uYbc5t4LOvY?t=570) shows the eShop browsing shelf. This port uses the lower screen to browse categories while the upper screen shows a photo and the current selection. Photos represent categories. Availability comes from the live Chalos API.

Move the Circle Pad left or right on the shelf and up or down in a list. Hold to scroll. Tap a neighboring photo to center it, then tap the center or press A to open. Hold to preview and slide off a target to cancel. Use L and R or tap the side arrows to move between pages. Pages wrap in both directions. Use the bottom controls to go back, undo a flavor, finish modifiers or view the cart. Tap a cart line to inspect it and use **Remove** to delete it. A brief delay on entering the confirmation screen keeps a double-tap from creating a payment link or clearing the cart.

The top right shows the 3DS battery level and a bolt during charging. The app polls PTMU every ten seconds and hides the battery when the service is unavailable. The previews use a simulated level of four out of five.

## Run

For emulator testing, open `build/3ds/chalos.3dsx` directly in a compatible emulator with network access. The app uses the 3DS socket service and libcurl with mbedTLS. The emulator must support socket access and DNS and have an accurate clock for HTTPS.

On a 3DS already set up for homebrew, extract `build/chalos-3ds.zip` to the SD card root. Alternatively copy `build/3ds/chalos.3dsx` to `/3ds/chalos/chalos.3dsx`. Launch Chalos Everywhere from the Homebrew Launcher. The TLS root certificate and launcher metadata are embedded.

| Control | Action |
| --- | --- |
| D-pad | Up and down in lists. Any direction on the shelf |
| Circle Pad | Left and right on the shelf, up and down in lists |
| L / R | Previous or next page on lists with more than four choices |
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


### Keeping photos aligned with live options

The shelf is rebuilt from the selected location’s menu. Empty categories disappear and burritos require both types and salsas. The order of JSON fields does not determine which picture or ordering flow a tile uses. Completely new product categories need explicit client support before they can be ordered.

Chalos returns option labels without photo IDs. [photos.def](../ports/3ds/photos.def) maps stable atlas slots to full Square photo IDs. Both the packer and the renderer read this manifest. The packer rejects missing files and duplicate or missing slots. New drink, burrito and sandwich labels can still be selected. They get a neutral placeholder until mapped in `match_photo` or `coffee_photo`. Empanadas use category photographs across flavors. Photos are bundled and cannot automatically reflect a changed storefront image. Rebuild both texture packs after changing the manifest.

### Menu photography, type and button glyphs

The photos in [art/photos](../ports/3ds/art/photos) come from the [Chalos Square storefront](https://chalossf.square.site/?location=QNBGK4VFMB5P4#ZVA6HGSXLOJQTP7NVXNALUJD). [pack_art.py](../ports/3ds/pack_art.py) maps product image IDs to 400 × 170 banners and square thumbnails. It uses the trio and dozen photographs for empanadas, plus breakfast burrito, chicken Milanese, drip coffee and cold brew. Confirm photo and font permissions before redistribution.

The checked-in atlas uses Rounded M+ 1c Bold. To build a personal copy with Fontworks Rodin, install Pillow and run the following from the repository root. The source OTFs stay outside the repo. The local pack in the ignored build directory takes precedence until moved aside.

```sh
python3 ports/3ds/pack_art.py --rodin-dir "/path/to/Fonts"
make 3ds-docker
make test-ui
build/test-ui build/rodin/ui.bin > build/rodin/screens.rgb
```

Use `python3 ports/3ds/pack_art.py` without arguments to regenerate the portable pack. Labels use printable ASCII. The packer draws A, B, X, Y and START at eight times display resolution, centers the visible lettering and downsamples each cap once. Host and console use the same packed artwork. The same pack contains the steaming empanada logo for the [loading screen](screens/loading.png). Regenerate any older local Rodin pack with the command above before building. No system dump is needed.

### Local music pack

With FFmpeg on the path, put the two recordings named `02. Loading.mp3` and `09. Ordering Western.mp3` in the same folder and run these from the project root.

```sh
python3 ports/3ds/pack_music.py "$HOME/Downloads"
make 3ds-docker
```

The loop points in the packer are specific to these recordings. Both 32 kHz mono PCM loops live in the ignored `build/music` folder and ship inside the personal 3DSX. Move the folder aside and rebuild for a silent package. Audio is optional. The music loops need about 5 MiB of linear memory. Sound effects can run independently if music is unavailable.

Loading plays through location selection. Choosing a venue crossfades to Ordering Western over 650 ms. Checkout confirmation brings back Loading, which fades to silence over 2.4 seconds at the QR screen. Returning to the cart brings back Ordering Western. The mix updates while HTTPS runs in the background.

### Local interface sounds

Run the packer with the numbered eShop MP3 archive and FFmpeg installed. The packer reads nine tracks directly from the ZIP and writes 32 kHz mono PCM to the ignored `build/music/effects.bin`. Move that file aside and rebuild to keep music alone.

```sh
python3 ports/3ds/pack_effects.py "$HOME/Downloads/Nintendo eShop (3DS) - Sound Effects (MP3).zip"
make 3ds-docker
```

[effects.def](../ports/3ds/effects.def) lists the track numbers, peak levels and two playback groups. Repack after editing it. Shelf pops, list clicks and option sounds share one DSP channel. Opening, backing out, adding, removing, errors and QR display share another. A new sound replaces the previous one in its group. Cancelled touches and animation frames produce no events. The QR sound means the code is ready to scan. Only Square can confirm payment.
