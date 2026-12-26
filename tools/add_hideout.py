#!/usr/bin/env python3
"""Add the multiplayer treehouse, terminal, and Russian labels to scene.z."""

import struct
import sys
import zlib

import numpy as np
from PIL import Image, ImageDraw, ImageFont


def vertex(position, color, uv=(0.0, 0.0)):
    return [*position, *uv, *color]


def box(center, size, color):
    result = []
    center = np.asarray(center, dtype=float)
    size = np.asarray(size, dtype=float)
    for axis in range(3):
        u, v = [index for index in range(3) if index != axis]
        for sign in (-1, 1):
            for a, b in [(-1, -1), (1, -1), (1, 1), (-1, -1), (1, 1), (-1, 1)]:
                point = np.zeros(3)
                point[axis] = sign
                point[u] = a
                point[v] = b
                result.append(vertex(center + point * size / 2, color))
    return result


def beam(start, end, radius, color, sides=8):
    start, end = np.asarray(start, float), np.asarray(end, float)
    direction = end - start
    length = np.linalg.norm(direction)
    if length == 0:
        return []
    direction /= length
    basis = np.cross(direction, [0, 0, 1] if abs(direction[2]) < 0.9 else [1, 0, 0])
    basis /= np.linalg.norm(basis)
    across = np.cross(direction, basis)
    result = []
    for index in range(sides):
        a = index * 2 * np.pi / sides
        b = (index + 1) * 2 * np.pi / sides
        first = basis * np.cos(a) + across * np.sin(a)
        second = basis * np.cos(b) + across * np.sin(b)
        result.extend(vertex(point, color) for point in (
            start + first * radius, start + second * radius,
            end + second * radius, start + first * radius,
            end + second * radius, end + first * radius,
        ))
    return result


def ball(center, radius, color):
    golden = (1 + 5 ** 0.5) / 2
    points = np.array([
        (-1, golden, 0), (1, golden, 0), (-1, -golden, 0), (1, -golden, 0),
        (0, -1, golden), (0, 1, golden), (0, -1, -golden), (0, 1, -golden),
        (golden, 0, -1), (golden, 0, 1), (-golden, 0, -1), (-golden, 0, 1),
    ], dtype=float) / np.hypot(1, golden)
    faces = [
        (0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11),
        (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8),
        (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9),
        (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1),
    ]
    points = points * radius + np.asarray(center, dtype=float)
    return [vertex(points[index], color) for face in faces for index in face]


def roof_panel(center, size, angle, color):
    vertices = np.asarray(box((0, 0, 0), size, color), dtype="<f4").reshape(-1, 8)
    c, s = np.cos(angle), np.sin(angle)
    x, y = vertices[:, 0].copy(), vertices[:, 1].copy()
    vertices[:, 0] = c * x - s * y + center[0]
    vertices[:, 1] = s * x + c * y + center[1]
    vertices[:, 2] += center[2]
    return vertices.tolist()


def label(text, background, color, font_size):
    image = Image.new("RGBA", (1024, 288), background)
    draw = ImageDraw.Draw(image)
    font = ImageFont.truetype(
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", font_size
    )
    draw.rounded_rectangle((9, 9, 1014, 278), radius=28, outline=(214, 180, 129, 255), width=8)
    draw.multiline_text(
        (512, 144), text, font=font, fill=color, anchor="mm", align="center",
        spacing=10, stroke_width=2, stroke_fill=(16, 11, 9, 255),
    )
    return image.tobytes()


def read_scene(path):
    packed = open(path, "rb").read()
    raw = zlib.decompress(packed[4:])
    offset = 0

    def read(fmt):
        nonlocal offset
        result = struct.unpack_from("<" + fmt, raw, offset)
        offset += struct.calcsize("<" + fmt)
        return result

    textures = []
    for _ in range(read("i")[0]):
        width, height = read("ii")
        size = width * height * 4
        textures.append((width, height, raw[offset:offset + size]))
        offset += size

    meshes = []
    for _ in range(read("i")[0]):
        texture, group, count = read("iii")
        params = read("10f")
        vertices = np.frombuffer(raw, dtype="<f4", count=count * 8, offset=offset)
        offset += count * 32
        meshes.append((texture, group, params, vertices.copy()))

    tree_count = read("i")[0]
    trees = np.frombuffer(raw, dtype="<f4", count=tree_count * 3, offset=offset).copy()
    if offset + tree_count * 12 != len(raw):
        raise ValueError("scene.z has an unsupported or corrupt layout")
    if any(group in (17, 18) for _, group, _, _ in meshes):
        raise ValueError("scene.z already contains the multiplayer treehouse")
    return textures, meshes, trees


def make_treehouse():
    bark = (0.24, 0.105, 0.055)
    dark_wood = (0.16, 0.064, 0.034)
    planks = (0.43, 0.22, 0.10)
    light_wood = (0.56, 0.32, 0.15)
    leaf = (0.12, 0.28, 0.11)
    cabin = []

    for x, z in [(-2.15, -1.8), (2.15, -1.8), (-2.15, 1.8), (2.15, 1.8)]:
        cabin += beam((x, 0, z), (x * 0.87, 2.55, z * 0.88), 0.34, bark, 9)
    cabin += beam((0, 0, 0.15), (0.12, 5.2, 0.1), 0.52, bark, 10)
    for index in range(6):
        angle = index * 2.1
        start = np.array((0.12, 3.5 + index * 0.16, 0.1))
        end = start + np.array((np.cos(angle) * 2.0, 0.9, np.sin(angle) * 2.0))
        cabin += beam(start, end, 0.13, bark, 6)
        cabin += ball(end, 0.85, leaf if index % 2 else (0.17, 0.33, 0.12))

    cabin += box((0, 2.42, 0), (5.15, 0.3, 4.55), planks)
    cabin += box((0, 2.62, 1.98), (4.15, 1.9, 0.18), dark_wood)
    cabin += box((-2.0, 3.28, 0), (0.18, 1.5, 3.9), planks)
    cabin += box((2.0, 3.28, 0), (0.18, 1.5, 3.9), planks)
    cabin += box((-1.6, 3.33, -1.92), (1.0, 1.6, 0.16), light_wood)
    cabin += box((1.6, 3.33, -1.92), (1.0, 1.6, 0.16), light_wood)
    cabin += box((0, 4.0, -1.92), (2.25, 0.25, 0.16), dark_wood)
    cabin += roof_panel((-1.13, 4.14, 0), (2.65, 0.2, 4.5), 0.37, dark_wood)
    cabin += roof_panel((1.13, 4.14, 0), (2.65, 0.2, 4.5), -0.37, dark_wood)

    for x in (-1.95, 1.95):
        cabin += box((x, 2.96, -2.03), (0.14, 0.78, 0.15), light_wood)
        cabin += box((x, 2.96, 2.03), (0.14, 0.78, 0.15), light_wood)
    cabin += box((0, 2.96, 2.03), (3.9, 0.78, 0.15), light_wood)

    for x in (-1.62, 1.62):
        cabin += beam((x, 0.25, -2.55), (x, 2.35, -2.55), 0.09, bark, 7)
    for y in np.arange(0.45, 2.3, 0.34):
        cabin += box((0, y, -2.55), (3.25, 0.095, 0.15), light_wood)

    return np.asarray(cabin, dtype="<f4")


def make_computer():
    wood = (0.35, 0.19, 0.09)
    dark_wood = (0.16, 0.064, 0.034)
    case = (0.075, 0.09, 0.12)
    screen = (0.015, 0.12, 0.16)
    computer = []
    computer += box((-1.25, 2.94, 0.0), (1.72, 0.14, 1.25), wood)
    computer += box((-1.25, 3.38, 0.08), (0.15, 0.72, 0.97), case)
    computer += box((-1.34, 3.42, 0.08), (0.025, 0.56, 0.78), screen)
    computer += box((-1.2, 3.03, -0.45), (0.75, 0.075, 0.31), case)
    computer += box((-1.2, 3.078, -0.45), (0.68, 0.012, 0.24), (0.62, 0.65, 0.68))
    for row in range(3):
        for column in range(8):
            computer += box(
                (-1.47 + column * 0.078, 3.087, -0.53 + row * 0.064),
                (0.042, 0.009, 0.034), (0.12, 0.14, 0.15),
            )
    computer += beam((-1.28, 3.02, 0.58), (-1.28, 3.13, 0.58), 0.085, case)
    computer += ball((-1.28, 3.17, 0.58), 0.115, (0.95, 0.025, 0.035))
    computer += box((-1.25, 2.58, 0), (2.05, 0.12, 1.55), dark_wood)
    return np.asarray(computer, dtype="<f4")


def write_scene(path, textures, meshes, trees):
    raw = struct.pack("<i", len(textures))
    for width, height, data in textures:
        raw += struct.pack("<ii", width, height) + data
    raw += struct.pack("<i", len(meshes))
    for texture, group, params, vertices in meshes:
        vertices = np.asarray(vertices, dtype="<f4").reshape(-1, 8)
        raw += struct.pack("<iii10f", texture, group, len(vertices), *params)
        raw += vertices.tobytes()
    raw += struct.pack("<i", len(trees) // 3) + np.asarray(trees, dtype="<f4").tobytes()
    with open(path, "wb") as scene:
        scene.write(struct.pack("<I", len(raw)) + zlib.compress(raw, 9))


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: python tools/add_hideout.py app/src/main/assets/scene.z")
    path = sys.argv[1]
    textures, meshes, trees = read_scene(path)
    new_textures = [
        label("МУЛЬТИПЛЕЕР\nИ УБЕЖИЩЕ", (51, 32, 23, 255), (255, 228, 190, 255), 76),
        label("НАЖМИТЕ ЛЮБУЮ КНОПКУ\nЧТОБЫ ВОЙТИ\nГОЛОСОВОЙ ЧАТ", (8, 19, 26, 255), (157, 244, 221, 255), 43),
        label("ГОЛОСОВОЙ ЧАТ\nМИКРОФОН ВКЛЮЧЁН\nКРАСНАЯ КНОПКА — НАЗАД", (8, 19, 26, 255), (157, 244, 221, 255), 43),
        label("СЕРВЕР ИЛИ МИКРОФОН\nНЕДОСТУПЕН\nПРОВЕРЬТЕ СОЕДИНЕНИЕ\nИ РАЗРЕШЕНИЕ QUEST", (42, 12, 17, 255), (255, 184, 184, 255), 36),
    ]
    textures.extend((1024, 288, data) for data in new_textures)
    meshes.extend([
        (0, 17, (0.0,) * 10, make_treehouse()),
        (0, 18, (0.0,) * 10, make_computer()),
    ])
    write_scene(path, textures, meshes, trees)
    print(f"Added treehouse, computer, Russian labels; {len(meshes)} meshes, {len(textures)} textures")


if __name__ == "__main__":
    main()
