"""Compare packed convimg data with each original RGBA pixel."""
import re
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
entries = (ROOT / "art/shards.gpl").read_text().splitlines()[4:]
colors = [tuple(map(int, line.split()[:3])) for line in entries]
paths = sorted((ROOT / "art/sprites").glob("*.png"))
if len(paths) != 28 or len(set(colors)) != 15:
    raise ValueError("Expected 28 frames and 15 opaque colors")

for path in paths:
    source = (ROOT / "obj/gfx" / (path.stem + ".c")).read_text()
    data = bytes(int(pair, 16) for pair in re.findall(r"0x([0-9a-fA-F]{2})", source))
    if len(data) != 128:
        raise ValueError(f"{path}: expected 128 bytes, found {len(data)}")
    with Image.open(path) as image:
        if image.format != "PNG" or image.size != (16, 16) or image.mode != "RGBA":
            raise ValueError(f"{path}: expected 16x16 RGBA PNG")
        if not image.getbbox():
            raise ValueError(f"{path}: no visible pixels")
        for pos in range(256):
            xy = pos % 16, pos // 16
            r, g, b, a = image.getpixel(xy)
            index = data[pos // 2] >> 4 if pos % 2 == 0 else data[pos // 2] & 15
            if index == 0 and a == 0:
                continue
            if index and a == 255 and (r, g, b) == colors[index - 1]:
                continue
            raise ValueError(f"{path}: palette or alpha mismatch at {xy}")
print(f"Matched all {len(paths) * 256} pixels across {len(paths)} frames")
