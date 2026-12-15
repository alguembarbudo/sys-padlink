#!/usr/bin/env python3
"""Prepare compact BGR8 controller thumbnails from the repository contact sheet.

This tool intentionally uses only the Python standard library so the 3DS build
does not depend on Pillow or ImageMagick.
"""

import argparse
import os
import struct
import sys
import zlib


PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
THUMB_WIDTH = 160
THUMB_HEIGHT = 112

# Normalized crop rectangles in the existing five-controller contact sheet:
# Joy-Con, DualSense, Xbox, Steam Deck, and retro controller.
CROPS = {
    "joycon": (0.012, 0.370, 0.202, 0.610),
    "dualsense": (0.208, 0.370, 0.401, 0.610),
    "xbox": (0.407, 0.370, 0.601, 0.610),
    "steam": (0.608, 0.370, 0.798, 0.610),
    "retro": (0.804, 0.370, 0.990, 0.610),
}


def paeth(a, b, c):
    p = a + b - c
    pa = abs(p - a)
    pb = abs(p - b)
    pc = abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def decode_png(path):
    with open(path, "rb") as stream:
        data = stream.read()

    if not data.startswith(PNG_SIGNATURE):
        raise ValueError("The source file is not a PNG image.")

    offset = len(PNG_SIGNATURE)
    width = height = bit_depth = color_type = interlace = None
    palette = None
    transparency = None
    compressed = bytearray()

    while offset + 12 <= len(data):
        length = struct.unpack(">I", data[offset:offset + 4])[0]
        kind = data[offset + 4:offset + 8]
        begin = offset + 8
        end = begin + length
        if end + 4 > len(data):
            raise ValueError("PNG chunk is truncated.")
        chunk = data[begin:end]
        offset = end + 4

        if kind == b"IHDR":
            width, height, bit_depth, color_type, compression, filt, interlace = (
                struct.unpack(">IIBBBBB", chunk)
            )
            if compression != 0 or filt != 0:
                raise ValueError("Unsupported PNG compression/filter method.")
        elif kind == b"PLTE":
            palette = chunk
        elif kind == b"tRNS":
            transparency = chunk
        elif kind == b"IDAT":
            compressed.extend(chunk)
        elif kind == b"IEND":
            break

    if not width or not height:
        raise ValueError("PNG dimensions are missing.")
    if bit_depth != 8 or interlace != 0:
        raise ValueError("The contact sheet must be 8-bit, non-interlaced PNG.")

    channels_by_type = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}
    channels = channels_by_type.get(color_type)
    if channels is None:
        raise ValueError("Unsupported PNG color type: {}".format(color_type))
    if color_type == 3 and palette is None:
        raise ValueError("Indexed PNG is missing its palette.")

    stride = width * channels
    raw = zlib.decompress(bytes(compressed))
    expected = height * (stride + 1)
    if len(raw) != expected:
        raise ValueError("Unexpected decompressed PNG size.")

    decoded = bytearray(height * stride)
    previous = bytearray(stride)
    cursor = 0

    for y in range(height):
        filter_type = raw[cursor]
        cursor += 1
        scanline = bytearray(raw[cursor:cursor + stride])
        cursor += stride

        if filter_type == 1:
            for i in range(stride):
                left = scanline[i - channels] if i >= channels else 0
                scanline[i] = (scanline[i] + left) & 0xFF
        elif filter_type == 2:
            for i in range(stride):
                scanline[i] = (scanline[i] + previous[i]) & 0xFF
        elif filter_type == 3:
            for i in range(stride):
                left = scanline[i - channels] if i >= channels else 0
                up = previous[i]
                scanline[i] = (scanline[i] + ((left + up) // 2)) & 0xFF
        elif filter_type == 4:
            for i in range(stride):
                left = scanline[i - channels] if i >= channels else 0
                up = previous[i]
                upper_left = previous[i - channels] if i >= channels else 0
                scanline[i] = (scanline[i] + paeth(left, up, upper_left)) & 0xFF
        elif filter_type != 0:
            raise ValueError("Unsupported PNG row filter: {}".format(filter_type))

        row_start = y * stride
        decoded[row_start:row_start + stride] = scanline
        previous = scanline

    rgb = bytearray(width * height * 3)
    for pixel in range(width * height):
        src = pixel * channels
        dst = pixel * 3

        if color_type == 0:
            red = green = blue = decoded[src]
            alpha = 255
        elif color_type == 2:
            red, green, blue = decoded[src:src + 3]
            alpha = 255
        elif color_type == 3:
            index = decoded[src]
            p = index * 3
            if p + 2 >= len(palette):
                raise ValueError("PNG palette index is out of range.")
            red, green, blue = palette[p:p + 3]
            alpha = transparency[index] if transparency and index < len(transparency) else 255
        elif color_type == 4:
            red = green = blue = decoded[src]
            alpha = decoded[src + 1]
        else:
            red, green, blue, alpha = decoded[src:src + 4]

        if alpha != 255:
            # Composite any transparent pixels over the sheet's neutral gray.
            red = (red * alpha + 164 * (255 - alpha)) // 255
            green = (green * alpha + 163 * (255 - alpha)) // 255
            blue = (blue * alpha + 160 * (255 - alpha)) // 255

        rgb[dst:dst + 3] = bytes((red, green, blue))

    return width, height, rgb


def resize_crop_to_bgr(rgb, source_width, source_height, rect):
    left, top, right, bottom = rect
    x0 = max(0, min(source_width - 1, int(round(left * source_width))))
    y0 = max(0, min(source_height - 1, int(round(top * source_height))))
    x1 = max(x0 + 1, min(source_width, int(round(right * source_width))))
    y1 = max(y0 + 1, min(source_height, int(round(bottom * source_height))))
    crop_width = x1 - x0
    crop_height = y1 - y0

    result = bytearray(THUMB_WIDTH * THUMB_HEIGHT * 3)

    for dy in range(THUMB_HEIGHT):
        fy = y0 + ((dy + 0.5) * crop_height / THUMB_HEIGHT) - 0.5
        fy = max(float(y0), min(float(y1 - 1), fy))
        y_low = int(fy)
        y_high = min(y1 - 1, y_low + 1)
        y_weight = fy - y_low

        for dx in range(THUMB_WIDTH):
            fx = x0 + ((dx + 0.5) * crop_width / THUMB_WIDTH) - 0.5
            fx = max(float(x0), min(float(x1 - 1), fx))
            x_low = int(fx)
            x_high = min(x1 - 1, x_low + 1)
            x_weight = fx - x_low

            dst = (dy * THUMB_WIDTH + dx) * 3
            for channel in range(3):
                p00 = rgb[(y_low * source_width + x_low) * 3 + channel]
                p10 = rgb[(y_low * source_width + x_high) * 3 + channel]
                p01 = rgb[(y_high * source_width + x_low) * 3 + channel]
                p11 = rgb[(y_high * source_width + x_high) * 3 + channel]

                top_value = p00 + (p10 - p00) * x_weight
                bottom_value = p01 + (p11 - p01) * x_weight
                value = int(round(top_value + (bottom_value - top_value) * y_weight))

                # The 3DS framebuffer uses BGR8 byte order.
                result[dst + (2 - channel)] = max(0, min(255, value))

    return result


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--input", required=True, help="Five-controller PNG contact sheet")
    parser.add_argument("--output", required=True, help="Output directory for BGR8 thumbnails")
    args = parser.parse_args()

    width, height, rgb = decode_png(args.input)
    if width < 1000 or height < 500:
        raise ValueError(
            "Unexpected contact-sheet size: {}x{}".format(width, height)
        )

    os.makedirs(args.output, exist_ok=True)

    print("Controller image source: {}x{}".format(width, height))
    for name, rect in CROPS.items():
        output = os.path.join(args.output, name + ".bgr")
        bgr = resize_crop_to_bgr(rgb, width, height, rect)
        with open(output, "wb") as stream:
            stream.write(bgr)
        print(
            "Prepared {}: {}x{} BGR8 ({} bytes)".format(
                name, THUMB_WIDTH, THUMB_HEIGHT, len(bgr)
            )
        )

    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:
        print("Controller image preparation failed: {}".format(exc), file=sys.stderr)
        sys.exit(1)
