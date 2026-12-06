#!/usr/bin/env python3
"""Converts an xwd screenshot (24/32-bit TrueColor, as tools/launch.sh
takes them) to PNG with the standard library alone.

    tools/xwd2png.py shot.xwd shot.png
"""
import struct
import sys
import zlib


def read_xwd(path):
    data = open(path, 'rb').read()
    header_size = struct.unpack_from('>I', data, 0)[0]
    order = '>' if struct.unpack_from('>I', data, 4)[0] == 7 else '<'
    fields = struct.unpack_from(order + '25I', data, 0)
    (_, _, _, depth, width, height, _, byte_order, _, _, _, bits_per_pixel,
     bytes_per_line, _, red_mask, green_mask, blue_mask, _, _, ncolors) = fields[:20]
    offset = header_size + ncolors * 12
    if bits_per_pixel not in (24, 32):
        raise SystemExit(f'{bits_per_pixel} bits per pixel is not handled')
    pixel_order = '<' if byte_order == 0 else '>'

    def shift(mask):
        return (mask & -mask).bit_length() - 1

    rs, gs, bs = shift(red_mask), shift(green_mask), shift(blue_mask)
    step = bits_per_pixel // 8
    rows = []
    for y in range(height):
        line = data[offset + y * bytes_per_line: offset + y * bytes_per_line + width * step]
        out = bytearray(width * 3)
        for x in range(width):
            if step == 4:
                v = struct.unpack_from(pixel_order + 'I', line, x * 4)[0]
            else:
                b = line[x * 3: x * 3 + 3]
                v = int.from_bytes(b, 'little' if pixel_order == '<' else 'big')
            out[x * 3] = (v & red_mask) >> rs
            out[x * 3 + 1] = (v & green_mask) >> gs
            out[x * 3 + 2] = (v & blue_mask) >> bs
        rows.append(bytes(out))
    return width, height, rows


def write_png(path, width, height, rows):
    def chunk(kind, body):
        return struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body))

    raw = b''.join(b'\0' + row for row in rows)
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n')
        f.write(chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)))
        f.write(chunk(b'IDAT', zlib.compress(raw, 6)))
        f.write(chunk(b'IEND', b''))


if __name__ == '__main__':
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    write_png(sys.argv[2], *read_xwd(sys.argv[1]))
