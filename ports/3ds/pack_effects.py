"""Build a local sound bank from the numbered eShop MP3 collection."""
from array import array
from pathlib import Path
import re
import struct
import subprocess
import sys
from zipfile import ZipFile

manifest = Path(__file__).with_name("effects.def").read_text()
bank = bytearray(b"SFX1")
with ZipFile(sys.argv[1]) as archive:
    for line in manifest.splitlines():
        if not line.startswith("EFFECT("):
            continue
        cue, number, peak, group = map(str.strip, line[7:-1].split(","))
        matches = [p for p in archive.namelist()
                   if re.fullmatch(number + r" .+\.mp3", Path(p).name, re.I)]
        if len(matches) != 1:
            raise ValueError(f"Expected one MP3 for track {number}, found {matches}")
        pcm = array("h", subprocess.check_output([
            "ffmpeg", "-v", "error", "-i", "pipe:0", "-t", "3", "-ar", "32000",
            "-ac", "1", "-f", "s16le", "-"
        ], input=archive.read(matches[0])))
        if sys.byteorder != "little":
            pcm.byteswap()
        scale = int(peak) / max(map(abs, pcm))
        # Pad to a cache line so all DSP buffers start aligned.
        samples = array("h", (round(s * scale) for s in pcm))
        samples.extend([0] * (-len(samples) % 16))
        if sys.byteorder != "little":
            samples.byteswap()
        bank.extend(struct.pack("<II", int(number), len(samples)))
        bank.extend(samples.tobytes())
        print(f"{cue:8} {len(samples)/32000:.3f}s  {matches[0]}")

out = Path("build/music/effects.bin")
out.parent.mkdir(parents=True, exist_ok=True)
out.write_bytes(bank)
