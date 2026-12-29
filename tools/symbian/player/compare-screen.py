#!/usr/bin/env python3
"""The player's screen against the PC's picture of the same step (player.md "Checking it").

    compare-screen.py SCREEN.png FRAME.bmp TURN [TOLERANCE [SHARE]]

SCREEN.png is the emulator's (or a phone's) whole screen as captured; FRAME.bmp the PC's frame of the same step drawn
small as the player draws it (reborn-headless --pictures --small-pictures: an 8-bit BMP, 480 x 360, with its palette),
or in the modern look (reborn --pictures --renderer modern --size 640x360 --small-overlay: 24 bits a pixel);
TURN how the player turned the picture on that screen (its log's "the picture turned": 0 none, 1 clockwise,
2 anticlockwise). The frame is placed in the middle of the screen as turned and compared pixel by pixel with the
capture (made smaller when it holds each pixel as a block): the screen's bars must be black, each channel of the
picture within TOLERANCE (default 2: the display's own rounding) but for at most SHARE per cent of its pixels (default
0; two graphics chips put the edges of the modern picture's triangles on other pixels). Prints the largest difference
and how many pixels differ; ends with 0 when it passes, 1 when not, 2 on a wrong call. Standard library only (PNG read with zlib).
"""
import struct
import sys
import zlib


def read_png(path):
    """The PNG's width, height and rows of (r, g, b): 8-bit RGB or RGBA, not interlaced."""
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"{path}: not a PNG")
    at = 8
    width = height = 0
    colour = depth = None
    idat = bytearray()
    while at < len(data):
        length, kind = struct.unpack(">I4s", data[at:at + 8])
        chunk = data[at + 8:at + 8 + length]
        at += 12 + length
        if kind == b"IHDR":
            width, height, depth, colour, _, _, interlace = struct.unpack(">IIBBBBB", chunk)
            if depth != 8 or colour not in (2, 6) or interlace != 0:
                raise ValueError(f"{path}: only 8-bit RGB or RGBA without interlacing (depth {depth} colour {colour})")
        elif kind == b"IDAT":
            idat += chunk
        elif kind == b"IEND":
            break
    channels = 3 if colour == 2 else 4
    raw = zlib.decompress(bytes(idat))
    stride = width * channels
    rows = []
    previous = bytearray(stride)
    at = 0
    for _ in range(height):
        kind = raw[at]
        line = bytearray(raw[at + 1:at + 1 + stride])
        at += 1 + stride
        for i in range(stride):
            a = line[i - channels] if i >= channels else 0
            b = previous[i]
            c = previous[i - channels] if i >= channels else 0
            if kind == 1:
                line[i] = (line[i] + a) & 0xFF
            elif kind == 2:
                line[i] = (line[i] + b) & 0xFF
            elif kind == 3:
                line[i] = (line[i] + (a + b) // 2) & 0xFF
            elif kind == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 0xFF
        rows.append([tuple(line[x * channels:x * channels + 3]) for x in range(width)])
        previous = line
    return width, height, rows


def read_frame(path):
    """The frame's 480 x 360 colours, or the modern picture's 640 x 360 (top down), each (r, g, b)."""
    data = open(path, "rb").read()
    if data[:2] != b"BM":
        raise ValueError(f"{path}: not a BMP")
    offset = struct.unpack_from("<I", data, 10)[0]
    header = struct.unpack_from("<I", data, 14)[0]
    width, height = struct.unpack_from("<ii", data, 18)
    bits = struct.unpack_from("<H", data, 28)[0]
    if bits == 24 and width == 640 and abs(height) == 360:
        stride = width * 3
        rows = [data[offset + y * stride:offset + (y + 1) * stride] for y in range(360)]
        if height > 0:
            rows.reverse()
        return [[(row[x + 2], row[x + 1], row[x]) for x in range(0, stride, 3)] for row in rows]
    if bits != 8 or width != 480 or abs(height) != 360:
        raise ValueError(f"{path}: not a 480 x 360 8-bit picture nor a 640 x 360 one of 24 bits")
    palette = [(data[14 + header + i * 4 + 2], data[14 + header + i * 4 + 1], data[14 + header + i * 4])
               for i in range(256)]
    rows = [data[offset + y * 480:offset + (y + 1) * 480] for y in range(360)]
    if height > 0:
        rows.reverse()
    return [[palette[index] for index in row] for row in rows]


def main():
    if len(sys.argv) not in (4, 5, 6):
        print(__doc__, file=sys.stderr)
        return 2
    width, height, screen = read_png(sys.argv[1])
    # The emulator's window on a display of a larger scale captures each of the phone's pixels as a block.
    scale = max(1, min(width, height) // 360)
    if scale > 1:
        if any(screen[y][x] != screen[y - y % scale][x - x % scale] for y in range(height) for x in range(width)):
            print(f"the capture {width} x {height} is not the screen's pixels {scale} times as large")
            return 1
        screen = [row[::scale] for row in screen[::scale]]
        width, height = width // scale, height // scale
    picture = read_frame(sys.argv[2])
    turn = int(sys.argv[3])
    tolerance = int(sys.argv[4]) if len(sys.argv) > 4 else 2
    share = float(sys.argv[5]) if len(sys.argv) > 5 else 0.0
    across, down = len(picture[0]), len(picture)
    wide, high = (height, width) if turn else (width, height)
    if wide < across or high < down:
        print(f"the screen {width} x {height} is smaller than the picture turned {turn}")
        return 1
    left, top = (wide - across) // 2, (high - down) // 2

    def place(x, y):  # the picture's pixel (x, y) on the screen, as ScreenPicture lays it
        if turn == 0:
            return left + x, top + y
        if turn == 1:
            return width - 1 - top - y, left + x
        return top + y, height - 1 - left - x

    inside = set()
    largest = 0
    differing = 0
    for y in range(down):
        for x in range(across):
            sx, sy = place(x, y)
            inside.add((sx, sy))
            difference = max(abs(a - b) for a, b in zip(picture[y][x], screen[sy][sx]))
            largest = max(largest, difference)
            differing += difference > tolerance
    bars = sum(1 for sy in range(height) for sx in range(width)
               if (sx, sy) not in inside and screen[sy][sx] != (0, 0, 0))
    print(f"the screen {width} x {height}, the picture turned {turn}: largest difference {largest}, "
          f"{differing} of {across * down} pixels beyond {tolerance}, {bars} pixels of the bars not black")
    return 0 if differing * 100 <= share * across * down and bars == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
