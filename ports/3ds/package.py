"""Check the embedded assets before writing the SD-card archive."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

binary = Path("build/3ds/chalos.3dsx").read_bytes()
if not binary.startswith(b"3DSX") or b"SMDH" not in binary:
    raise SystemExit("Invalid 3DSX or missing launcher metadata")
for name in ("config", "downtown", "taraval"):
    if Path(f"docs/live/{name}.json").read_bytes() in binary:
        raise SystemExit(f"Unexpected bundled {name} data")
if Path("ports/3ds/amazon-root.pem").read_bytes() not in binary:
    raise SystemExit("Missing TLS root")
with ZipFile("build/chalos-3ds.zip", "w", ZIP_DEFLATED) as archive:
    archive.writestr("3ds/chalos/chalos.3dsx", binary)
    for name in ("font-license.txt", "emoji-license.txt"):
        archive.write(Path("ports/3ds/art") / name, "3ds/chalos/" + name)
    license_text = Path("ports/3ds/vendor/qrcodegen.h").read_text().split("*/", 1)[0]
    archive.writestr("3ds/chalos/QR-LICENSE.txt", license_text.strip("/* \n") + "\n")
