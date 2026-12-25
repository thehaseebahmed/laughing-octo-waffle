"""Prints the colour just inside and just outside the top left corner of a centred 750-point panel.

usage: panel_corner.py SCREENSHOT.png    Reads the PNG itself, so it needs nothing installed.
"""
import struct
import sys
import zlib


def read_png(path):
    data = open(path, "rb").read()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", "not a PNG"
    at, idat = 8, b""
    while at < len(data):
        size, kind = struct.unpack(">I4s", data[at : at + 8])
        body = data[at + 8 : at + 8 + size]
        if kind == b"IHDR":
            width, height, depth, color, _, _, interlace = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            idat += body
        at += size + 12
    assert depth == 8 and color in (2, 6) and interlace == 0, "a kind of PNG this does not read"
    step = 3 if color == 2 else 4
    raw, stride, rows, last = zlib.decompress(idat), width * step, [], bytearray(width * step)
    for y in range(height):
        how, line = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1 : (y + 1) * (stride + 1)])
        for i in range(stride):
            a = line[i - step] if i >= step else 0
            b, c = last[i], last[i - step] if i >= step else 0
            if how == 1:
                line[i] = (line[i] + a) & 255
            elif how == 2:
                line[i] = (line[i] + b) & 255
            elif how == 3:
                line[i] = (line[i] + (a + b) // 2) & 255
            elif how == 4:
                p = a + b - c
                near = min((abs(p - a), 0, a), (abs(p - b), 1, b), (abs(p - c), 2, c))[2]
                line[i] = (line[i] + near) & 255
        rows.append(line)
        last = line
    return width, height, lambda x, y: tuple(rows[y][x * step : x * step + 3])


width, height, pixel = read_png(sys.argv[1])
left = (width - 750) // 2
middle = height // 2
# Up the panel's left edge, where its border is a straight line, to where the curve begins.
border = pixel(left, middle)
top = middle
while top > 0 and pixel(left, top - 1) == border:
    top -= 1
# 18 points further up, a 26-point curve has moved 7 points in, so 2 points in is outside the shape.
y = max(0, top - 18)
name = lambda c: "%d,%d,%d" % c
print("inside=%s outside=%s" % (name(pixel(left + 2, y)), name(pixel(left - 4, y))))
