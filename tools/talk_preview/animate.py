"""Make an animated WebP, which any browser plays, from the frames that talk_preview saved for one scenario.

    build/talk_preview/talk_preview out hold
    python3 tools/talk_preview/animate.py out/hold [slower]

Writes out/hold.webp. With slower = 4 it plays at a quarter of the speed. Needs Pillow.
"""

from pathlib import Path
import sys

from PIL import Image, ImageDraw


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    directory = Path(sys.argv[1])
    slower = float(sys.argv[2]) if len(sys.argv) == 3 else 1
    files = sorted(directory.glob("*.png"))
    if not files:
        sys.exit(f"no frames in {directory}")

    times = [int(file.stem) for file in files]
    # A gap comes from a long scenario, which is not saved in full. Do not wait for it.
    durations = [round(min(after - before, 50) * slower) for before, after in zip(times, times[1:])] + [1000]
    size = Image.open(files[0]).size
    outside = Image.new("L", size, 255)
    ImageDraw.Draw(outside).ellipse((0, 0, size[0] - 1, size[1] - 1), fill=0)
    frames = []
    for file in files:
        frame = Image.open(file).convert("RGB")
        frame.paste((32, 38, 44), mask=outside)
        frames.append(frame)
    output = directory.with_suffix(".webp")
    frames[0].save(output, save_all=True, append_images=frames[1:], duration=durations, loop=0, quality=80, method=2)
    print(output)


main()
