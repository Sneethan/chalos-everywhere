# Chalos Everywhere

Build a Chalos cart on unusual hardware and hand payment off to a phone.

[Nintendo 3DS homebrew](docs/3ds.md) loads live menus, builds a cart and generates a real Square payment QR after confirmation. Run `make 3ds-docker` to generate the SD card ZIP.

Run `make demo` from this directory with a C99 compiler and Make. It reads two captured menus and prints the menu and checkout JSON each device would generate. It makes no network calls.

- [Start here](docs/README.md) for the protocol and original Python client.
- [Inspect the captured responses](docs/live/README.md) for Downtown and Taraval.
- [Integrate the C core](docs/core.md) for device builds and offline tests.
