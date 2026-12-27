#!/usr/bin/env python3
"""Draws the launcher icon of Talk and writes it as a PAM file. Needs Pillow."""

import math

from PIL import ImageChops

from brushes import (BLACK, WHITE, black, blur, cradle, disc, edge, empty, inner_shadow, lay, opacity, pill, ramp,
                     save_icon, shade, shine, symbol, union)

# Colours of the Talk screen, from main/apps/app_talk/view/theme.h.
HANDS_FREE = (0x3A, 0xA0, 0xFF)
HANDS_FREE_DEEP = (0x8A, 0x6C, 0xFF)


def design():
    """The Talk screen in small: the voice leaves the microphone as rings of dots."""
    x = y = 100
    slots = 18
    tint = ramp([(0, HANDS_FREE), (1, HANDS_FREE_DEEP)], (45, 35), (155, 165))
    dots, light = empty(), empty()
    for ring, (radius, size, strength) in enumerate([(58, 4.0, 1.0), (69.5, 5.0, 0.92), (81.5, 6.0, 0.82)]):
        for slot in range(slots):
            turn = (slot + 0.5 * (ring % 2)) / slots
            # Two soft arms, as on the Talk screen while it listens.
            wave = 0.5 + 0.5 * math.cos(math.tau * (2 * turn - 0.25 - 0.12 * ring))
            angle = math.tau * turn
            place = x + math.sin(angle) * radius, y - math.cos(angle) * radius, size * (0.72 + 0.28 * wave)
            disc(*place, dots)
            light.paste(round(255 * strength * (0.70 + 0.30 * wave)), mask=disc(*place))
    orb = disc(x, y, 48)

    picture = shine(black(), tint, opacity(blur(orb, 11), 0.75))
    picture = shine(picture, tint, opacity(blur(light, 5), 0.60))
    picture = lay(picture, BLACK, dots)
    picture = lay(picture, tint, light)
    picture = lay(picture, tint, orb)
    picture = lay(picture, WHITE, ImageChops.multiply(orb, shade(0.34, 0.0, (66, 66), (134, 134))))
    picture = inner_shadow(picture, orb, 6, 0.35, (0x20, 0x10, 0x80))
    picture = edge(picture, orb)
    sign = union(
        pill(x - 11.5, 66, x + 11.5, 105),
        cradle(x, 94, 20, 6, 90),
        pill(x - 3, 112, x + 3, 129),
        pill(x - 12.5, 125, x + 12.5, 131),
    )
    return symbol(picture, sign, (0x20, 0x10, 0x80))


if __name__ == "__main__":
    save_icon(design(), "icon_talk")
