"""Prepare the supplied recordings locally. Loop lengths are in 32 kHz frames."""
from array import array
from pathlib import Path
import subprocess
import sys

out = Path("build/music")
out.mkdir(parents=True, exist_ok=True)
for source, name, period in [
    ("02. Loading.mp3", "loading", 1023935),
    ("09. Ordering Western.mp3", "ordering", 1626336),
]:
    samples = array("h", subprocess.check_output([
        "ffmpeg", "-v", "error", "-i", str(Path(sys.argv[1]) / source),
        "-ar", "32000", "-ac", "1", "-f", "s16le", "-"
    ]))
    if sys.byteorder != "little":
        samples.byteswap()
    # Both attacks start just after 500 ms. Blend into the second pass
    # over the first 100 ms so the end wraps continuously into the start.
    loop = samples[16000:16000 + period]
    if len(samples) < 19200 + period:
        raise ValueError(f"Recording too short: {source}")
    for i in range(3200):
        loop[i] = (samples[16000 + period + i] * (3200-i) + loop[i] * i) // 3200
    if sys.byteorder != "little":
        loop.byteswap()
    (out / (name + ".pcm")).write_bytes(loop.tobytes())
