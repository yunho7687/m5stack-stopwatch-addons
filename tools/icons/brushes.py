"""What the launcher icons are drawn with. Needs Pillow.

Every shape is drawn 8 times larger than the icon and averaged down, so all edges are smooth. The look follows the
stock icons: a coloured light behind frosted glass, a thin bright edge lit from the top left, and a glow on black.
The result is spread over the colours of the panel (RGB565) here, because bake_image.py only cuts the lower bits off.
"""

import math
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter

SIZE = 200  # The icon, in pixels. All lengths below are in these pixels.
SCALE = 8
FULL = SIZE * SCALE

WHITE = (255, 255, 255)
BLACK = (0, 0, 0)


def mix(first, second, part):
    return tuple(round(a + (b - a) * part) for a, b in zip(first, second))


# ---------------------------------- Shapes: masks of FULL x FULL, 255 inside ----------------------------------


def empty():
    return Image.new("L", (FULL, FULL), 0)


def draw_on(mask):
    pen = ImageDraw.Draw(mask)

    def box(x0, y0, x1, y1):
        return [round(x0 * SCALE), round(y0 * SCALE), round(x1 * SCALE) - 1, round(y1 * SCALE) - 1]

    return pen, box


def disc(x, y, radius, mask=None):
    mask = mask or empty()
    pen, box = draw_on(mask)
    pen.ellipse(box(x - radius, y - radius, x + radius, y + radius), fill=255)
    return mask


def pill(x0, y0, x1, y1, mask=None):
    """A bar with fully round ends."""
    mask = mask or empty()
    pen, box = draw_on(mask)
    pen.rounded_rectangle(box(x0, y0, x1, y1), radius=min(x1 - x0, y1 - y0) * SCALE / 2, fill=255)
    return mask


def cradle(x, y, radius, width, top, mask=None):
    """The U that holds a microphone: half a ring below y, with straight arms up to top."""
    mask = mask or empty()
    ring = ImageChops.subtract(disc(x, y, radius + width / 2), disc(x, y, radius - width / 2))
    pen, box = draw_on(ring)
    pen.rectangle(box(0, 0, SIZE, y), fill=0)
    mask.paste(255, mask=ring)
    for side in (x - radius, x + radius):
        pill(side - width / 2, top, side + width / 2, y + width / 2, mask)
        # The lower end of the arm is part of the ring, so only its upper end is round.
    return ImageChops.lighter(mask, ring)


def union(*masks):
    result = masks[0]
    for mask in masks[1:]:
        result = ImageChops.lighter(result, mask)
    return result


def cut(mask, hole):
    return ImageChops.subtract(mask, hole)


def blur(image, radius):
    return image.filter(ImageFilter.GaussianBlur(radius * SCALE))


def shrink(mask, width):
    """The mask without a band of this width along its edge."""
    result = mask
    for step in range(32):
        angle = math.tau * step / 32
        moved = ImageChops.offset(
            mask, round(math.cos(angle) * width * SCALE), round(math.sin(angle) * width * SCALE)
        )
        result = ImageChops.darker(result, moved)
    return result


def opacity(mask, part):
    return mask.point(lambda value: round(value * part))


# ---------------------------------------------- Colours and light ----------------------------------------------


def ramp(stops, start, end):
    """A straight colour gradient through (place 0..1, colour) stops, from start to end in icon pixels."""
    small = Image.new("RGB", (SIZE, SIZE))
    dx, dy = end[0] - start[0], end[1] - start[1]
    length = dx * dx + dy * dy
    pixels = []
    for y in range(SIZE):
        for x in range(SIZE):
            place = min(1.0, max(0.0, ((x + 0.5 - start[0]) * dx + (y + 0.5 - start[1]) * dy) / length))
            for (low, first), (high, second) in zip(stops, stops[1:]):
                if place <= high:
                    pixels.append(mix(first, second, (place - low) / (high - low)))
                    break
    small.putdata(pixels)
    return small.resize((FULL, FULL), Image.Resampling.BICUBIC)


def shade(first, second, start, end):
    """The same gradient as a mask, first and second are 0..1."""
    return ramp([(0, (round(first * 255),) * 3), (1, (round(second * 255),) * 3)], start, end).getchannel("R")


def lay(picture, colour, mask):
    """Paints a colour or an image over the picture where the mask is."""
    if isinstance(colour, tuple):
        colour = Image.new("RGB", (FULL, FULL), colour)
    return Image.composite(colour, picture, mask)


def shine(picture, colour, mask):
    """Adds light, as a glow does on black."""
    light = lay(Image.new("RGB", (FULL, FULL)), colour, mask)
    return ImageChops.screen(picture, light)


def edge(picture, mask, bright=0.95, dim=0.35, width=1.0):
    """The thin line of light on the edge of a piece of glass, brightest at the top left."""
    line = cut(mask, shrink(mask, width))
    left, top, right, bottom = (value / SCALE for value in mask.getbbox())
    light = shade(bright, dim, (left, top), (right, bottom))
    return lay(picture, WHITE, ImageChops.multiply(line, light))


def inner_shadow(picture, mask, depth, part, colour=BLACK):
    """Darkens the inside along the edge, which makes glass look thick."""
    outside = blur(ImageChops.invert(mask), depth)
    return lay(picture, colour, ImageChops.multiply(opacity(outside, part), mask))


def glass(picture, mask, frost=(0.46, 0.30), blurred=5.0, shadow=0.45):
    """A piece of frosted glass over the picture: what is behind it blurs and gets a veil of white."""
    left, top, right, bottom = (value / SCALE for value in mask.getbbox())
    behind = blur(picture, blurred)
    behind = lay(behind, WHITE, shade(*frost, (left, top), (right, bottom)))
    picture = Image.composite(behind, picture, mask)
    picture = inner_shadow(picture, mask, 5.0, shadow)
    return edge(picture, mask)


def symbol(picture, mask, shadow=(0, 0, 0), part=0.30):
    """A white sign on top of everything, with a soft shadow below it."""
    dark = ImageChops.offset(blur(mask, 2.5), 0, round(1.5 * SCALE))
    picture = lay(picture, shadow, opacity(dark, part))
    top, bottom = mask.getbbox()[1] / SCALE, mask.getbbox()[3] / SCALE
    return lay(picture, ramp([(0, WHITE), (1, (0xEC, 0xE6, 0xF4))], (0, top), (0, bottom)), mask)


def fade_out(picture, width=14):
    """Ends every glow before the border, where the launcher would show the cut as a straight line."""
    small = Image.new("L", (SIZE, SIZE))
    near = [min(1.0, min(at, SIZE - 1 - at) / width) for at in range(SIZE)]
    ease = [part * part * (3 - 2 * part) for part in near]
    small.putdata([round(255 * across * down) for down in ease for across in ease])
    return lay(black(), picture, small.resize((FULL, FULL), Image.Resampling.BICUBIC))


def black():
    return Image.new("RGB", (FULL, FULL))


# ----------------------------------------------------- Output -----------------------------------------------------


def to_panel_colours(image):
    """Rounds to RGB565 and hands the error on to the next pixels, so soft glows show no steps. Black stays black."""
    width, height = image.size
    source = image.tobytes()
    result = bytearray(len(source))
    for channel, bits in enumerate((5, 6, 5)):
        top = (1 << bits) - 1
        below = [0.0] * (width + 2)
        for y in range(height):
            ahead, here, below = 0.0, below, [0.0] * (width + 2)
            for x in range(width):
                at = (y * width + x) * 3 + channel
                if max(source[at - channel : at - channel + 3]) < 3:
                    ahead = 0.0
                    continue
                wanted = source[at] + ahead + here[x + 1]
                level = min(top, max(0, round(wanted * top / 255)))
                error = wanted - level * 255 / top
                result[at] = level << (8 - bits) | level >> (2 * bits - 8)
                ahead = error * 7 / 16
                below[x] += error * 3 / 16
                below[x + 1] += error * 5 / 16
                below[x + 2] += error / 16
    return Image.frombytes("RGB", image.size, bytes(result))


def save_pam(image, name):
    """Writes the icon to main/assets/images, where the build takes it from."""
    path = Path(__file__).resolve().parents[2] / f"main/assets/images/{name}.pam"
    header = f"P7\nWIDTH {image.width}\nHEIGHT {image.height}\nDEPTH 3\nMAXVAL 255\nTUPLTYPE RGB\nENDHDR\n"
    path.write_bytes(header.encode("ascii") + image.tobytes())
    print(path)


def save_icon(picture, name):
    save_pam(to_panel_colours(fade_out(picture).reduce(SCALE)), name)
