"""Draws the sprites of the example scene "sprites": a knight, as Aseprite would save it, with its layers, its tags, a slice and
an event, and a sheet of treasures of different sizes. Nothing but Python is needed:

    python scripts/make_sample_knight.py samples/sandbox/assets/sprites
"""

import math
import pathlib
import struct
import sys
import zlib

SIZE = 32

OUTLINE = (34, 32, 52, 255)
STEEL = (155, 173, 183, 255)
LIGHT = (203, 219, 252, 255)
DARK = (89, 103, 125, 255)
RED = (172, 50, 50, 255)
DEEP_RED = (115, 33, 48, 255)
GOLD = (251, 200, 54, 255)
DEEP_GOLD = (193, 121, 36, 255)
BROWN = (102, 57, 49, 255)
GLOW = (99, 155, 255, 255)
GREEN = (106, 190, 48, 255)
DEEP_GREEN = (55, 120, 60, 255)
PINK = (215, 123, 186, 255)
WHITE = (255, 255, 255, 255)


class Picture:
    def __init__(self, width=SIZE, height=SIZE):
        self.width, self.height = width, height
        self.pixels = {}

    def dot(self, x, y, color):
        x, y = int(round(x)), int(round(y))
        if 0 <= x < self.width and 0 <= y < self.height:
            self.pixels[x, y] = color

    def box(self, left, top, width, height, color):
        for y in range(height):
            for x in range(width):
                self.dot(left + x, top + y, color)

    def line(self, start, end, color, thick=1):
        steps = int(max(abs(end[0] - start[0]), abs(end[1] - start[1])) * 2) + 1
        for step in range(steps + 1):
            x = start[0] + (end[0] - start[0]) * step / steps
            y = start[1] + (end[1] - start[1]) * step / steps
            for other in range(thick):
                self.dot(x, y + other, color)

    def outlined(self):
        """The same with a dark line around it."""
        around = Picture(self.width, self.height)
        for x, y in self.pixels:
            for side in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                around.dot(x + side[0], y + side[1], OUTLINE)
        around.pixels.update(self.pixels)
        return around

    def cel(self):
        """What is drawn alone: its corner, its size and its bytes."""
        if not self.pixels:
            return None
        left, top = min(x for x, _ in self.pixels), min(y for _, y in self.pixels)
        width = max(x for x, _ in self.pixels) - left + 1
        height = max(y for _, y in self.pixels) - top + 1
        return left, top, width, height, self.bytes(left, top, width, height)

    def bytes(self, left=0, top=0, width=None, height=None):
        return b"".join(bytes(self.pixels.get((left + x, top + y), (0, 0, 0, 0)))
                        for y in range(height or self.height) for x in range(width or self.width))


# ---- The knight, one pose for each frame

def cape(up, wave):
    picture = Picture()
    for row in range(11):
        back = 8 - row // 3 - int(round(wave * row / 10))
        picture.box(back, 13 + up + row, 13 - back, 1, DEEP_RED if row % 4 == 3 else RED)
    return picture.outlined()


def body(up, front, rear):
    picture = Picture()
    # The legs: how far each foot is from the middle, and how high.
    for (step, lift), color in ((rear, DARK), (front, STEEL)):
        picture.line((14, 23 + up), (14 + step, 28 - lift), color, 2)
        picture.box(13 + int(step), 28 - lift, 4, 2, BROWN)
    picture.box(11, 14 + up, 8, 9, STEEL)
    picture.box(16, 14 + up, 3, 9, LIGHT)
    picture.box(11, 21 + up, 8, 1, BROWN)
    picture.dot(15, 21 + up, GOLD)
    # The helmet, its visor, and a plume.
    picture.box(10, 5 + up, 10, 8, STEEL)
    picture.box(16, 5 + up, 3, 3, LIGHT)
    picture.box(15, 8 + up, 5, 2, OUTLINE)
    picture.box(17, 11 + up, 3, 1, DARK)
    picture.box(8, 3 + up, 6, 2, RED)
    picture.box(7, 4 + up, 2, 3, DEEP_RED)
    return picture.outlined()


def sword(up, hand, angle):
    picture = Picture()
    x, y = hand[0], hand[1] + up
    way = math.cos(math.radians(angle)), -math.sin(math.radians(angle))
    picture.line((x, y), (x + way[0] * 12, y + way[1] * 12), LIGHT, 2)
    picture.line((x - way[1] * 2.4 + way[0] * 2, y + way[0] * 2.4 + way[1] * 2),
                 (x + way[1] * 2.4 + way[0] * 2, y - way[0] * 2.4 + way[1] * 2), GOLD)
    picture.box(int(round(x)) - 1, int(round(y)) - 1, 3, 3, DARK)
    return picture.outlined()


def glint(up, hand, start, end):
    """The trail of a blow."""
    picture = Picture()
    for step in range(41):
        angle = math.radians(start + (end - start) * step / 40)
        for radius in range(10, 10 + 1 + step // 10):
            picture.dot(hand[0] + math.cos(angle) * radius, hand[1] + up - math.sin(angle) * radius, GLOW)
    return picture


HAND = (19, 19)
REST = 62
STAND = ((2, 0), (-2, 0))

# The height of the body, the wave of the cape, the feet, the angle of the sword, the trail of it, and how long it stays.
poses = []
for breath in (0, 0, 1, 1):
    poses.append((breath, breath, STAND, REST - breath * 4, None, 180))
for step in range(6):
    stride = math.sin(step / 6 * math.tau)
    other = math.cos(step / 6 * math.tau)
    feet = ((stride * 5, 2 if other > 0.4 else 0), (-stride * 5, 2 if other < -0.4 else 0))
    poses.append((-1 if step % 3 == 1 else 0, 3 + step % 2, feet, REST - 22, None, 90))
poses += [(0, 1, ((3, 0), (-2, 0)), 100, None, 90), (1, 2, ((3, 0), (-3, 0)), 140, None, 180),
          (1, 4, ((5, 0), (-4, 0)), 10, (130, 10), 60), (1, 4, ((5, 0), (-4, 0)), -20, (60, -20), 240),
          (0, 2, STAND, 30, None, 120)]
tags = [("idle", 0, 3, 2, 0), ("run", 4, 9, 0, 0), ("attack", 10, 14, 0, 1)]
SWING = 12


# ---- The file, as Aseprite describes it

def text(value):
    encoded = value.encode("utf-8")
    return struct.pack("<H", len(encoded)) + encoded


def chunk(kind, content):
    return struct.pack("<IH", len(content) + 6, kind) + content


def layer(name, kind=0, level=0, blend=0, opacity=255):
    return chunk(0x2004, struct.pack("<HHHHHHB3x", 1 | 2, kind, level, 0, 0, blend, opacity) + text(name))


def knight():
    frames = []
    for index, (up, wave, (front, rear), angle, trail, duration) in enumerate(poses):
        chunks = []
        if index == 0:
            chunks.append(chunk(0x2007, struct.pack("<HHI8x", 1, 0, 0)))
            chunks += [layer("Cape"), layer("Body"), layer("Weapon", kind=1), layer("Sword", level=1),
                       layer("Glint", level=1, blend=16, opacity=190)]
            content = struct.pack("<H8x", len(tags))
            for name, first, last, direction, repeat in tags:
                content += struct.pack("<HHBH6x4x", first, last, direction, repeat) + text(name)
            chunks.append(chunk(0x2018, content))
            # Its head alone, for an interface.
            chunks.append(chunk(0x2022, struct.pack("<III", 1, 0, 0) + text("portrait") + struct.pack("<IiiII", 0, 6, 2, 16, 13)))
        drawn = [(0, cape(up, wave)), (1, body(up, front, rear)), (3, sword(up, HAND, angle))]
        if trail:
            drawn.append((4, glint(up, HAND, *trail)))
        for place, picture in drawn:
            left, top, width, height, pixels = picture.cel()
            chunks.append(chunk(0x2005, struct.pack("<HhhBHh5xHH", place, left, top, 255, 2, 0, width, height) + zlib.compress(pixels, 9)))
            if index == SWING and place == 3:
                chunks.append(chunk(0x2020, struct.pack("<I", 1) + text("event:swing")))
        data = b"".join(chunks)
        frames.append(struct.pack("<IHHH2xI", len(data) + 16, 0xF1FA, len(chunks), duration, len(chunks)) + data)
    data = b"".join(frames)
    header = struct.pack("<IHHHHHIH8xB3xHBBhhHH", len(data) + 128, 0xA5E0, len(frames), SIZE, SIZE, 32, 1 | 2, 100, 0, 0, 1, 1, 0, 0, 16, 16)
    return header.ljust(128, b"\0") + data


# ---- The treasures, each of its size, on one sheet

def treasures():
    sheet = Picture(64, 32)

    def place(left, top, picture):
        for (x, y), color in picture.outlined().pixels.items():
            sheet.dot(left + x, top + y, color)

    potion = Picture(16, 20)
    potion.box(6, 2, 4, 2, BROWN)
    potion.box(6, 4, 4, 4, LIGHT)
    for row, half in enumerate((3, 4, 5, 5, 5, 5, 4, 3)):
        potion.box(8 - half, 8 + row, half * 2, 1, PINK if row > 1 else LIGHT)
    potion.box(5, 11, 1, 3, WHITE)
    place(0, 0, potion)

    gem = Picture(14, 13)
    for row, half in enumerate((3, 5, 5, 4, 3, 2, 1)):
        gem.box(7 - half, 2 + row, half, 1, GREEN)
        gem.box(7, 2 + row, half, 1, DEEP_GREEN)
    gem.box(4, 3, 2, 1, WHITE)
    place(17, 3, gem)

    key = Picture(12, 22)
    for x, y in ((4, 1), (5, 1), (6, 1), (3, 2), (7, 2), (3, 3), (7, 3), (3, 4), (7, 4), (4, 5), (5, 5), (6, 5)):
        key.dot(x, y, GOLD)
    key.box(5, 6, 1, 12, GOLD)
    key.box(6, 13, 2, 1, DEEP_GOLD)
    key.box(6, 16, 3, 1, DEEP_GOLD)
    place(32, 0, key)

    chest = Picture(20, 18)
    chest.box(2, 3, 16, 12, BROWN)
    chest.box(2, 7, 16, 1, OUTLINE)
    for x in (2, 16):
        chest.box(x, 3, 2, 12, GOLD)
    chest.box(8, 6, 4, 4, GOLD)
    chest.box(9, 8, 2, 1, OUTLINE)
    place(44, 2, chest)

    coin = Picture(10, 10)
    for row, half in enumerate((2, 3, 3, 3, 3, 2)):
        coin.box(5 - half, 2 + row, half * 2, 1, GOLD)
        coin.dot(5 + half - 1, 2 + row, DEEP_GOLD)
    place(18, 20, coin)
    return sheet


def png(picture):
    rows = picture.bytes()
    stride = picture.width * 4
    packed = zlib.compress(b"".join(b"\0" + rows[y * stride:(y + 1) * stride] for y in range(picture.height)), 9)
    made = b"\x89PNG\r\n\x1a\n"
    for kind, content in ((b"IHDR", struct.pack(">IIBBBBB", picture.width, picture.height, 8, 6, 0, 0, 0)), (b"IDAT", packed), (b"IEND", b"")):
        made += struct.pack(">I", len(content)) + kind + content + struct.pack(">I", zlib.crc32(kind + content))
    return made


if __name__ == "__main__":
    folder = pathlib.Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "knight.aseprite").write_bytes(knight())
    (folder / "treasures.png").write_bytes(png(treasures()))
