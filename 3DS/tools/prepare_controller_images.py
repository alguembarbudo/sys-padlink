#!/usr/bin/env python3
"""Prepare transparent BGRA8 controller thumbnails for the 3DS build.

Only Python's standard library is required. The existing contact sheet has a
neutral gray studio background, so a border-connected color key removes that
background while retaining the controller silhouettes and soft edges.
"""

import argparse
from array import array
import os
import struct
import sys
import zlib

PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
THUMB_WIDTH = 160
THUMB_HEIGHT = 112

# Normalized crops in reference/incoming/gemini.png.
CROPS = {
    "joycon": (0.012, 0.370, 0.202, 0.625, False),
    "dualsense": (0.208, 0.370, 0.401, 0.625, False),
    "xbox": (0.407, 0.370, 0.601, 0.625, False),
    "steam": (0.608, 0.370, 0.798, 0.625, False),
    "retro": (0.804, 0.370, 0.990, 0.625, False),
    # Keep each Joy-Con upright and centered in its own transparent canvas.
    "joycon_left": (0.014, 0.370, 0.103, 0.625, True),
    "joycon_right": (0.104, 0.370, 0.202, 0.625, True),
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
                scanline[i] = (scanline[i] + ((left + previous[i]) // 2)) & 0xFF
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

    rgba = bytearray(width * height * 4)
    for pixel in range(width * height):
        src = pixel * channels
        dst = pixel * 4

        if color_type == 0:
            red = green = blue = decoded[src]
            alpha = 255
            if transparency and len(transparency) >= 2:
                transparent_gray = struct.unpack(">H", transparency[:2])[0] & 0xFF
                if red == transparent_gray:
                    alpha = 0
        elif color_type == 2:
            red, green, blue = decoded[src:src + 3]
            alpha = 255
            if transparency and len(transparency) >= 6:
                tr, tg, tb = struct.unpack(">HHH", transparency[:6])
                if red == (tr & 0xFF) and green == (tg & 0xFF) and blue == (tb & 0xFF):
                    alpha = 0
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

        rgba[dst:dst + 4] = bytes((red, green, blue, alpha))

    return width, height, rgba


def remove_gray_background(rgba, width, height):
    """Key out only gray pixels connected to the outer image border."""
    samples = []
    step_x = max(1, width // 160)
    step_y = max(1, height // 96)

    for x in range(0, width, step_x):
        for y in (0, height - 1):
            p = (y * width + x) * 4
            samples.append((rgba[p], rgba[p + 1], rgba[p + 2]))
    for y in range(0, height, step_y):
        for x in (0, width - 1):
            p = (y * width + x) * 4
            samples.append((rgba[p], rgba[p + 1], rgba[p + 2]))

    count = max(1, len(samples))
    background = tuple(
        sum(pixel[channel] for pixel in samples) // count
        for channel in range(3)
    )

    pixel_count = width * height
    candidates = bytearray(pixel_count)
    for index in range(pixel_count):
        p = index * 4
        distance = (
            abs(rgba[p] - background[0])
            + abs(rgba[p + 1] - background[1])
            + abs(rgba[p + 2] - background[2])
        )
        if distance <= 72:
            candidates[index] = 1

    visited = bytearray(pixel_count)
    queue = array("I")

    def enqueue(index):
        if candidates[index] and not visited[index]:
            visited[index] = 1
            queue.append(index)

    for x in range(width):
        enqueue(x)
        enqueue((height - 1) * width + x)
    for y in range(height):
        enqueue(y * width)
        enqueue(y * width + width - 1)

    head = 0
    while head < len(queue):
        index = queue[head]
        head += 1
        x = index % width
        y = index // width
        if x > 0:
            enqueue(index - 1)
        if x + 1 < width:
            enqueue(index + 1)
        if y > 0:
            enqueue(index - width)
        if y + 1 < height:
            enqueue(index + width)

    # Feather the keyed edge to avoid a gray fringe after downsampling.
    for index in queue:
        p = index * 4
        distance = (
            abs(rgba[p] - background[0])
            + abs(rgba[p + 1] - background[1])
            + abs(rgba[p + 2] - background[2])
        )
        if distance <= 24:
            key_alpha = 0
        elif distance >= 72:
            key_alpha = 255
        else:
            key_alpha = ((distance - 24) * 255 + 24) // 48
        rgba[p + 3] = (rgba[p + 3] * key_alpha + 127) // 255

    return rgba


def resize_crop_to_bgra(rgba, source_width, source_height, rect, contain=False):
    left, top, right, bottom = rect
    x0 = max(0, min(source_width - 1, int(round(left * source_width))))
    y0 = max(0, min(source_height - 1, int(round(top * source_height))))
    x1 = max(x0 + 1, min(source_width, int(round(right * source_width))))
    y1 = max(y0 + 1, min(source_height, int(round(bottom * source_height))))
    crop_width = x1 - x0
    crop_height = y1 - y0

    if contain:
        scale = min(THUMB_WIDTH / crop_width, THUMB_HEIGHT / crop_height)
        draw_width = max(1, int(round(crop_width * scale)))
        draw_height = max(1, int(round(crop_height * scale)))
        offset_x = (THUMB_WIDTH - draw_width) // 2
        offset_y = (THUMB_HEIGHT - draw_height) // 2
    else:
        draw_width = THUMB_WIDTH
        draw_height = THUMB_HEIGHT
        offset_x = 0
        offset_y = 0

    result = bytearray(THUMB_WIDTH * THUMB_HEIGHT * 4)

    for dy in range(draw_height):
        fy = y0 + ((dy + 0.5) * crop_height / draw_height) - 0.5
        fy = max(float(y0), min(float(y1 - 1), fy))
        y_low = int(fy)
        y_high = min(y1 - 1, y_low + 1)
        y_weight = fy - y_low

        for dx in range(draw_width):
            fx = x0 + ((dx + 0.5) * crop_width / draw_width) - 0.5
            fx = max(float(x0), min(float(x1 - 1), fx))
            x_low = int(fx)
            x_high = min(x1 - 1, x_low + 1)
            x_weight = fx - x_low

            samples = (
                ((y_low * source_width + x_low) * 4, (1.0 - x_weight) * (1.0 - y_weight)),
                ((y_low * source_width + x_high) * 4, x_weight * (1.0 - y_weight)),
                ((y_high * source_width + x_low) * 4, (1.0 - x_weight) * y_weight),
                ((y_high * source_width + x_high) * 4, x_weight * y_weight),
            )
            alpha_sum = 0.0
            premultiplied = [0.0, 0.0, 0.0]

            for src, weight in samples:
                alpha = rgba[src + 3] / 255.0
                weighted_alpha = alpha * weight
                alpha_sum += weighted_alpha
                premultiplied[0] += rgba[src + 2] * weighted_alpha
                premultiplied[1] += rgba[src + 1] * weighted_alpha
                premultiplied[2] += rgba[src] * weighted_alpha

            dst = ((dy + offset_y) * THUMB_WIDTH + dx + offset_x) * 4
            if alpha_sum > 0.0001:
                result[dst] = max(0, min(255, int(round(premultiplied[0] / alpha_sum))))
                result[dst + 1] = max(0, min(255, int(round(premultiplied[1] / alpha_sum))))
                result[dst + 2] = max(0, min(255, int(round(premultiplied[2] / alpha_sum))))
                result[dst + 3] = max(0, min(255, int(round(alpha_sum * 255))))
    return result


def put_pixel(rgba, width, height, x, y, color):
    if 0 <= x < width and 0 <= y < height:
        p = (y * width + x) * 4
        rgba[p:p + 4] = bytes((color[0], color[1], color[2], 255))


def fill_ellipse(rgba, width, height, x0, y0, x1, y1, color):
    cx = (x0 + x1 - 1) / 2.0
    cy = (y0 + y1 - 1) / 2.0
    rx = max(0.5, (x1 - x0) / 2.0)
    ry = max(0.5, (y1 - y0) / 2.0)
    for y in range(max(0, y0), min(height, y1)):
        ny = (y + 0.5 - cy) / ry
        for x in range(max(0, x0), min(width, x1)):
            nx = (x + 0.5 - cx) / rx
            if nx * nx + ny * ny <= 1.0:
                put_pixel(rgba, width, height, x, y, color)


def fill_roundrect(rgba, width, height, x, y, w, h, radius, color):
    x2 = x + w
    y2 = y + h
    inner_left = x + radius
    inner_right = x2 - radius
    inner_top = y + radius
    inner_bottom = y2 - radius
    radius_sq = radius * radius

    for py in range(max(0, y), min(height, y2)):
        nearest_y = min(max(py + 0.5, inner_top), inner_bottom)
        for px in range(max(0, x), min(width, x2)):
            nearest_x = min(max(px + 0.5, inner_left), inner_right)
            dx = px + 0.5 - nearest_x
            dy = py + 0.5 - nearest_y
            if dx * dx + dy * dy <= radius_sq:
                put_pixel(rgba, width, height, px, py, color)


def draw_glyph_3x5(rgba, width, height, x, y, letter, color):
    glyphs = {
        "A": ("010", "101", "111", "101", "101"),
        "B": ("110", "101", "110", "101", "110"),
        "X": ("101", "101", "010", "101", "101"),
        "Y": ("101", "101", "010", "010", "010"),
    }
    for row, pattern in enumerate(glyphs[letter]):
        for col, bit in enumerate(pattern):
            if bit == "1":
                put_pixel(rgba, width, height, x + col, y + row, color)


def generate_switch_pro_bgra():
    # Draw at 2x resolution, then downsample with alpha-aware interpolation.
    scale = 2
    width = THUMB_WIDTH * scale
    height = THUMB_HEIGHT * scale
    rgba = bytearray(width * height * 4)

    def e(x0, y0, x1, y1, color):
        fill_ellipse(rgba, width, height, x0 * scale, y0 * scale,
                     x1 * scale, y1 * scale, color)

    def rr(x, y, w, h, radius, color):
        fill_roundrect(rgba, width, height, x * scale, y * scale,
                       w * scale, h * scale, radius * scale, color)

    outline = (17, 22, 29)
    shell = (57, 66, 78)
    highlight = (87, 98, 112)
    dark = (20, 25, 32)
    button = (38, 45, 54)
    silver = (132, 143, 155)
    white = (226, 232, 238)
    red = (218, 65, 71)
    green = (66, 177, 116)
    blue = (70, 133, 211)
    yellow = (224, 184, 72)

    # Outer shell and the two characteristic downward handles.
    rr(18, 12, 124, 68, 28, outline)
    e(8, 48, 65, 112, outline)
    e(95, 48, 152, 112, outline)
    rr(20, 43, 120, 43, 20, outline)

    rr(22, 15, 116, 62, 26, shell)
    e(14, 54, 59, 106, shell)
    e(101, 54, 146, 106, shell)
    rr(25, 44, 110, 34, 16, shell)
    rr(31, 19, 98, 9, 5, highlight)

    # D-pad, left stick and right stick.
    e(23, 41, 51, 69, dark)
    rr(33, 43, 8, 25, 3, silver)
    rr(25, 51, 24, 8, 3, silver)
    rr(35, 45, 4, 21, 2, button)
    rr(27, 53, 20, 4, 2, button)

    e(51, 62, 77, 88, outline)
    e(54, 65, 74, 85, silver)
    e(57, 68, 71, 82, button)
    e(98, 65, 124, 91, outline)
    e(101, 68, 121, 88, silver)
    e(104, 71, 118, 85, button)

    # Four face buttons with small high-contrast legends.
    face_buttons = (
        (126, 39, blue, "X"),
        (138, 52, green, "A"),
        (126, 65, red, "B"),
        (114, 52, yellow, "Y"),
    )
    for cx, cy, color, letter in face_buttons:
        e(cx - 6, cy - 6, cx + 6, cy + 6, outline)
        e(cx - 4, cy - 4, cx + 4, cy + 4, button)
        draw_glyph_3x5(rgba, width, height, (cx - 1) * scale,
                       (cy - 2) * scale, letter, white)

    # Plus/minus, home, capture and player indicator details.
    rr(82, 35, 12, 2, 1, silver)
    rr(87, 30, 2, 12, 1, silver)
    rr(66, 35, 8, 2, 1, silver)
    e(82, 61, 94, 73, outline)
    e(84, 63, 92, 71, button)
    e(28, 82, 38, 92, outline)
    rr(31, 84, 4, 6, 1, silver)
    for offset in range(3):
        e((76 + offset * 4), 21, (78 + offset * 4), 23, green)

    # Downsample with premultiplied-alpha interpolation.
    output = bytearray(THUMB_WIDTH * THUMB_HEIGHT * 4)
    for y in range(THUMB_HEIGHT):
        sy = y * 2
        for x in range(THUMB_WIDTH):
            sx = x * 2
            samples = (
                ((sy * width + sx) * 4, 0.25),
                ((sy * width + sx + 1) * 4, 0.25),
                (((sy + 1) * width + sx) * 4, 0.25),
                (((sy + 1) * width + sx + 1) * 4, 0.25),
            )
            alpha_sum = 0.0
            premultiplied = [0.0, 0.0, 0.0]
            for src, weight in samples:
                alpha = rgba[src + 3] / 255.0
                wa = alpha * weight
                alpha_sum += wa
                premultiplied[0] += rgba[src] * wa
                premultiplied[1] += rgba[src + 1] * wa
                premultiplied[2] += rgba[src + 2] * wa
            dst = (y * THUMB_WIDTH + x) * 4
            if alpha_sum > 0.0001:
                # Store B,G,R,A for the GSP_BGR8 framebuffer compositor.
                output[dst] = int(round(premultiplied[2] / alpha_sum))
                output[dst + 1] = int(round(premultiplied[1] / alpha_sum))
                output[dst + 2] = int(round(premultiplied[0] / alpha_sum))
                output[dst + 3] = int(round(alpha_sum * 255))
    return output


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--input", required=True, help="Five-controller PNG contact sheet")
    parser.add_argument("--output", required=True, help="Output directory for transparent BGRA8 thumbnails")
    args = parser.parse_args()

    width, height, rgba = decode_png(args.input)
    if width < 1000 or height < 500:
        raise ValueError("Unexpected contact-sheet size: {}x{}".format(width, height))

    remove_gray_background(rgba, width, height)
    os.makedirs(args.output, exist_ok=True)

    print("Controller image source: {}x{}".format(width, height))
    assets = dict(CROPS)
    for name, (left, top, right, bottom, contain) in assets.items():
        output = os.path.join(args.output, name + ".bgra")
        bgra = resize_crop_to_bgra(
            rgba, width, height, (left, top, right, bottom), contain
        )
        with open(output, "wb") as stream:
            stream.write(bgra)
        print("Prepared {}: {}x{} BGRA8 ({} bytes)".format(
            name, THUMB_WIDTH, THUMB_HEIGHT, len(bgra)
        ))

    switch_pro = generate_switch_pro_bgra()
    with open(os.path.join(args.output, "switchpro.bgra"), "wb") as stream:
        stream.write(switch_pro)
    print("Prepared switchpro: {}x{} BGRA8 ({} bytes)".format(
        THUMB_WIDTH, THUMB_HEIGHT, len(switch_pro)
    ))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:
        print("Controller image preparation failed: {}".format(exc), file=sys.stderr)
        sys.exit(1)
