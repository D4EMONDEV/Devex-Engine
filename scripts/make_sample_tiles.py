"""Draws the tiles of the example scene "tiles": an isometric island with what stands on it, a map of hexagons, and roads on squares
whose pieces are drawn once and turned. Nothing but Python is needed:

    python scripts/make_sample_tiles.py samples/sandbox/assets/textures
"""

import math
import pathlib
import random
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from make_sample_knight import Picture, png  # noqa: E402

GRASS = ((92, 154, 62), (104, 168, 70), (80, 139, 57))
SAND = ((224, 200, 137), (233, 211, 152), (211, 184, 121))
DIRT = ((140, 98, 64), (152, 109, 72), (124, 85, 56))
SOIL = ((116, 78, 54), (90, 60, 45))
STONE = ((138, 142, 156), (154, 158, 171), (121, 125, 140))
WATER = ((58, 122, 189), (72, 138, 203), (49, 107, 172))
LEAF = ((52, 112, 60), (68, 135, 66), (40, 90, 54))
BARK = ((104, 68, 48), (84, 54, 40))
WOOD = ((166, 118, 72), (184, 134, 84), (138, 94, 58))
FOAM = (196, 226, 240)
DARK = (44, 40, 60)


def solid(color, light=1.0):
    return tuple(max(0, min(255, round(part * light))) for part in color) + (255,)


class Sheet:
    """Drawings of one size, side by side."""

    def __init__(self, columns, rows, width, height):
        self.columns, self.width, self.height = columns, width, height
        self.picture = Picture(columns * width, rows * height)
        self.count = 0

    def add(self, drawing):
        left, top = self.count % self.columns * self.width, self.count // self.columns * self.height
        for (x, y), color in drawing.pixels.items():
            self.picture.dot(left + x, top + y, color)
        self.count += 1
        return self.count - 1


def speckled(colors, chance):
    """One of the colours, mostly the first."""
    roll = chance.random()
    return colors[0] if roll < 0.72 else colors[1] if roll < 0.88 else colors[2]


# ---- The isometric island: the diamond of a cell is 32 by 16 pixels

ISO_WIDTH, ISO_HEIGHT = 32, 16


def diamond():
    """The pixels of a diamond, each with where it is along the two sides: 0 to 1 towards the right, then towards the left."""
    for y in range(ISO_HEIGHT):
        for x in range(ISO_WIDTH):
            across, up = (x + 0.5) / ISO_WIDTH - 0.5, 0.5 - (y + 0.5) / ISO_HEIGHT
            right, left = up + across + 0.5, up - across + 0.5
            if 0 <= right < 1 and 0 <= left < 1:
                yield x, y, right, left


def ground(top, depth, side, seed, beach=()):
    """A block seen from above: its top, `depth` pixels of its sides under it, and sand along the sides of `beach`."""
    chance = random.Random(seed)
    picture = Picture(ISO_WIDTH, 32)
    lowest = {}
    for x, y, right, left in diamond():
        lowest[x] = max(lowest.get(x, 0), y)
        edges = {"top_right": 1 - right, "top_left": 1 - left, "bottom_left": right, "bottom_right": left}
        sand = any(edges[name] < 0.27 + 0.05 * math.sin(x * 1.3 + y) for name in beach)
        picture.dot(x, 8 + y, solid(speckled(SAND if sand else top, chance)))
    for x, y in lowest.items():
        for down in range(1, depth + 1):
            shade = 0.8 if x < ISO_WIDTH / 2 else 1.0
            picture.dot(x, 8 + y + down, solid(side[0] if down < depth - 1 else side[1], shade))
    return picture


def water(step):
    picture = Picture(ISO_WIDTH, 32)
    for x, y, right, left in diamond():
        wave = math.sin((right * 2 + left) * math.tau + step * math.tau / 4) + math.sin((left * 2 - right) * math.tau - step * math.tau / 4)
        color = WATER[1] if wave > 0.9 else WATER[2] if wave < -0.9 else WATER[0]
        picture.dot(x, 8 + y, solid(FOAM if wave > 1.85 else color))
    return picture


SIDES = ("top_right", "top_left", "bottom_left", "bottom_right")


def island():
    """Land with a beach on each side that is not land, by the bits of SIDES, then a path, and the four frames of the water."""
    sheet = Sheet(8, 3, ISO_WIDTH, 32)
    for bits in range(16):
        sheet.add(ground(GRASS, 7, SOIL, bits, [side for index, side in enumerate(SIDES) if not bits >> index & 1]))
    sheet.add(ground(DIRT, 7, SOIL, 40))
    sheet.add(ground(STONE, 7, (STONE[2], SOIL[1]), 41))
    for step in range(4):
        sheet.add(water(step))
    return sheet.picture


def block(height, top, side, seed):
    """A block as high as `height` pixels over its cell."""
    chance = random.Random(seed)
    picture = Picture(ISO_WIDTH, 48)
    floor = 48 - ISO_HEIGHT
    lowest = {}
    for x, y, _, _ in diamond():
        lowest[x] = max(lowest.get(x, 0), y)
    for x, y in lowest.items():
        for up in range(height):
            joint = (up % 8 == 0) or ((x + (up // 8 % 2) * 4) % 8 == 0)
            shade = (0.72 if x < ISO_WIDTH / 2 else 0.95) * (0.8 if joint else 1)
            picture.dot(x, floor + y - up, solid(side, shade))
    for x, y, _, _ in diamond():
        picture.dot(x, floor + y - height, solid(speckled(top, chance)))
    return picture


def blob(picture, x, y, width, height, colors, seed):
    chance = random.Random(seed)
    for row in range(-height, height + 1):
        for column in range(-width, width + 1):
            if (column / width) ** 2 + (row / height) ** 2 <= 1:
                lit = column / width + row / height < -0.5
                low = row / height > 0.45
                picture.dot(x + column, y + row, solid(colors[1] if lit else colors[2] if low else speckled(colors, chance)))


def things():
    """What stands on the island, each on the diamond at the bottom of its drawing."""
    sheet = Sheet(7, 1, ISO_WIDTH, 48)
    sheet.add(block(16, STONE, STONE[0], 1))
    tree = Picture(ISO_WIDTH, 48)
    tree.box(14, 30, 4, 11, solid(BARK[0]))
    tree.box(14, 30, 1, 11, solid(BARK[1]))
    blob(tree, 16, 21, 11, 9, LEAF, 2)
    blob(tree, 15, 12, 8, 8, LEAF, 3)
    sheet.add(tree.outlined())
    pine = Picture(ISO_WIDTH, 48)
    pine.box(15, 34, 3, 7, solid(BARK[1]))
    for tier in range(3):
        for row in range(12):
            half = 2 + row * (9 - tier * 2) // 12
            for x in range(-half, half + 1):
                pine.dot(16 + x, 24 - tier * 8 + row, solid(LEAF[2 if x > half // 2 else 0], 0.85))
    sheet.add(pine.outlined())
    rock = Picture(ISO_WIDTH, 48)
    blob(rock, 16, 38, 8, 5, STONE, 4)
    blob(rock, 12, 40, 4, 3, STONE, 5)
    sheet.add(rock.outlined())
    crate = block(11, WOOD, WOOD[2], 6)
    small = Picture(ISO_WIDTH, 48)
    for (x, y), color in crate.pixels.items():
        small.dot(16 + (x - 16) * 0.7, 43 + (y - 47) * 0.8, color)
    sheet.add(small)
    flowers = Picture(ISO_WIDTH, 48)
    for x, y, color in ((10, 40, (240, 214, 92)), (15, 37, (233, 109, 128)), (20, 41, (238, 238, 246)), (23, 38, (240, 214, 92)), (14, 43, (233, 109, 128))):
        flowers.dot(x, y + 1, solid(LEAF[2]))
        flowers.box(x - 1, y - 1, 2, 2, solid(color))
    sheet.add(flowers)
    torch = Picture(ISO_WIDTH, 48)
    torch.box(15, 26, 2, 15, solid(BARK[0]))
    torch.box(13, 24, 6, 3, solid(STONE[2]))
    blob(torch, 16, 20, 2, 4, ((255, 200, 80), (255, 240, 170), (240, 130, 50)), 7)
    sheet.add(torch.outlined())
    return sheet.picture


# ---- The map of hexagons, 28 by 32 pixels, standing on a point

def hexagon(colors, seed, draw=None):
    chance = random.Random(seed)
    picture = Picture(28, 32)
    for y in range(32):
        for x in range(28):
            across, up = abs((x + 0.5) / 28 - 0.5), abs((y + 0.5) / 32 - 0.5)
            reach = max(across * 2, (up + across * 0.5) * 2)
            if reach <= 1:
                picture.dot(x, y, solid(speckled(colors, chance), 0.78 if reach > 0.92 else 1))
    if draw:
        draw(picture)
    return picture


def hexagons():
    """Meadow, forest, hills, mountain, sand, sea, and a village."""
    def forest(picture):
        for index, (x, y) in enumerate(((9, 12), (18, 11), (14, 18), (7, 21), (20, 20))):
            blob(picture, x, y, 4, 4, LEAF, index)

    def hills(picture):
        for x, y in ((9, 14), (18, 13), (14, 20)):
            for column in range(-5, 6):
                height = round(math.sqrt(25 - column * column) * 0.8)
                for row in range(height + 1):
                    picture.dot(x + column, y - row, solid(GRASS[1 if row > height - 2 else 2], 1.05 if column < 0 else 0.85))

    def mountain(picture):
        for x, y, size in ((10, 22, 11), (18, 23, 8)):
            for row in range(size * 3 // 2):
                half = round(size * (1 - row / (size * 1.5)))
                for column in range(-half, half + 1):
                    snow = row > size
                    picture.dot(x + column, y - row, solid((236, 240, 248) if snow else STONE[0], 1 if column < 0 else 0.78))

    def village(picture):
        for x, y in ((8, 16), (17, 13), (14, 22)):
            picture.box(x - 3, y - 2, 7, 5, solid((232, 214, 178)))
            picture.box(x, y, 2, 3, solid(BARK[1]))
            for row in range(4):
                picture.box(x - 4 + row, y - 3 - row, 9 - row * 2, 1, solid((178, 74, 62), 1 - row * 0.05))

    sheet = Sheet(7, 1, 28, 32)
    for index, (colors, draw) in enumerate(((GRASS, None), (GRASS, forest), (GRASS, hills), (STONE, mountain), (SAND, None), (WATER, None), (GRASS, village))):
        sheet.add(hexagon(colors, 60 + index, draw))
    return sheet.picture


# ---- Roads on squares of 16 pixels: each piece once, turned by the brush

def road(sides, seed):
    """A road to some of the right, the top, the left and the bottom."""
    chance = random.Random(seed)
    picture = Picture(16, 16)
    for y in range(16):
        for x in range(16):
            across, up = x - 7.5, 7.5 - y
            inside = math.hypot(across, up) < 4.6
            near = math.hypot(across, up) < 6
            for side, on in zip(((1, 0), (0, 1), (-1, 0), (0, -1)), sides):
                along, beside = across * side[0] + up * side[1], across * side[1] - up * side[0]
                inside = inside or (on and along > 0 and abs(beside) < 4.1)
                near = near or (on and along > 0 and abs(beside) < 5.1)
            color = speckled(DIRT, chance) if inside else DIRT[2] if near and any(sides) else speckled(GRASS, chance)
            picture.dot(x, y, solid(color))
    return picture


def roads():
    """An end, a straight road, a corner, a fork, a crossing, then meadows."""
    sheet = Sheet(8, 1, 16, 16)
    for index, sides in enumerate(((1, 0, 0, 0), (1, 0, 1, 0), (1, 1, 0, 0), (1, 1, 1, 0), (1, 1, 1, 1))):
        sheet.add(road(sides, 80 + index))
    for seed in range(3):
        chance = random.Random(100 + seed)
        meadow = Picture(16, 16)
        for y in range(16):
            for x in range(16):
                meadow.dot(x, y, solid(speckled(GRASS, chance)))
        for _ in range(seed * 3):
            x, y = chance.randrange(2, 13), chance.randrange(2, 13)
            meadow.box(x, y, 2, 2, solid(chance.choice(((240, 214, 92), (233, 109, 128), (238, 238, 246)))))
        sheet.add(meadow)
    return sheet.picture


def main():
    folder = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".")
    folder.mkdir(parents=True, exist_ok=True)
    for name, picture in (("island", island()), ("island_things", things()), ("hexagons", hexagons()), ("roads", roads())):
        (folder / (name + ".png")).write_bytes(png(picture))


if __name__ == "__main__":
    main()
