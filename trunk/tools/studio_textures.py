# Copyright (C) 2026 Oscar Pavon
#
# This program is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation; either version 2 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program; if not, write to the Free Software
# Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.

"""Tiling textures of the pengine window's models, and the way into their files.

A texture is made from a height field. A model names it, or the window gives it
to a cabinet. Colours are shades that the colour of the material multiplies.
"""
import json
import os
import struct
import zlib

import numpy as np

KINDS = ("color", "rough", "normal")


def write_png(path, pixels):
    height, width, _ = pixels.shape
    rows = b"".join(b"\0" + row.tobytes() for row in pixels)

    def chunk(name, data):
        return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))

    with open(path, "wb") as png:
        png.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
                  + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def grid(width, height):
    return np.meshgrid((np.arange(width) + 0.5) / width, (np.arange(height) + 0.5) / height)


def noise(random, width, height, cells_x, cells_y):
    """Smooth noise from 0 to 1 that tiles."""
    values = random.random((cells_y, cells_x))
    u, v = grid(width, height)
    x, y = u * cells_x, v * cells_y
    x0, y0 = x.astype(int), y.astype(int)
    fx, fy = x - x0, y - y0
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    x1, y1 = (x0 + 1) % cells_x, (y0 + 1) % cells_y
    top = values[y0, x0] * (1 - fx) + values[y0, x1] * fx
    bottom = values[y1, x0] * (1 - fx) + values[y1, x1] * fx
    return top * (1 - fy) + bottom * fy


def croc(random):
    """Rows of irregular scales with deep grooves between them."""
    size, columns, rows = 512, 8, 12
    u, v = grid(size, size)
    u = u + (noise(random, size, size, 24, 24) - 0.5) * 0.025
    v = v + (noise(random, size, size, 24, 24) - 0.5) * 0.018
    nearest, second = np.full(u.shape, 9.0), np.full(u.shape, 9.0)
    for row in range(rows):
        for column in range(columns):
            cu = (column + 0.5 * (row % 2) + random.uniform(-0.3, 0.3) + 0.5) / columns
            cv = (row + random.uniform(-0.25, 0.25) + 0.5) / rows
            du = (u - cu + 0.5) % 1 - 0.5
            dv = (v - cv + 0.5) % 1 - 0.5
            distance = np.hypot(du * columns, dv * rows * 1.1)
            second = np.minimum(second, np.maximum(nearest, distance))
            nearest = np.minimum(nearest, distance)
    edge = np.clip((second - nearest) / 0.42, 0, 1)
    pores = noise(random, size, size, 128, 128)
    height = np.sqrt(1 - (1 - edge) ** 2) + 0.08 * pores
    color = 0.45 + 0.5 * edge ** 0.5 + 0.05 * pores
    rough = 0.62 - 0.3 * edge ** 0.5 + 0.08 * pores
    return color, rough, height * 4


def brushed(random):
    """Metal with fine streaks along u."""
    width, height = 512, 256
    streaks = 0.6 * noise(random, width, height, 4, 256) + 0.4 * noise(random, width, height, 16, 128)
    wear = noise(random, width, height, 6, 3)
    color = np.clip(0.8 + 0.4 * (streaks - 0.5) + 0.2 * (wear - 0.5), 0, 1)
    rough = 0.35 + 0.2 * streaks + 0.1 * wear
    return color, rough, streaks * 0.35


def weave(random):
    """Eight threads each way, over and under."""
    size, threads = 256, 8
    u, v = grid(size, size)
    x, y = u * threads, v * threads
    across = np.sin(np.pi * (y % 1)) ** 0.5
    down = np.sin(np.pi * (x % 1)) ** 0.5
    wave = 0.5 + 0.5 * np.cos(np.pi * (x - 0.5)) * np.cos(np.pi * (y - 0.5))
    horizontal, vertical = across * (0.35 + 0.65 * wave), down * (1 - 0.65 * wave)
    fibres = noise(random, size, size, 64, 64)
    height = np.maximum(horizontal, vertical) + 0.1 * fibres
    tone = np.where(horizontal > vertical, 1.0, 0.45)
    color = np.clip(tone * (0.3 + 0.7 * height), 0, 1)
    rough = 0.6 + 0.25 * fibres
    return color, 0.2 + rough, height * 1.6


def tolex(random):
    """A fine pebbled grain."""
    size = 512
    grain = 0.7 * noise(random, size, size, 90, 90) + 0.3 * noise(random, size, size, 180, 180)
    pebbles = np.clip((grain - 0.35) / 0.3, 0, 1)
    return 0.72 + 0.28 * pebbles, 0.72 - 0.18 * pebbles, pebbles * 1.1


def tweed(random):
    """Diagonal twill in lengths of lighter and darker thread."""
    size, threads = 512, 48
    u, v = grid(size, size)
    twill = 0.5 + 0.5 * np.sin(2 * np.pi * threads * (u + v))
    ends = noise(random, size, size, threads, 12)
    fibres = noise(random, size, size, 160, 160)
    color = np.clip(0.35 + 0.45 * ends + 0.25 * twill + 0.2 * (fibres - 0.5), 0, 1)
    return color, 0.7 + 0.2 * fibres, (twill + 0.4 * fibres) * 1.8


def vinyl(random):
    """Smooth, with a trace of grain."""
    size = 256
    grain = noise(random, size, size, 80, 80)
    return 0.92 + 0.08 * grain, 0.3 + 0.08 * grain, grain * 0.5


def salt_and_pepper(random):
    """The weave in threads of two shades."""
    _, rough, height = weave(random)
    flecks = noise(random, 256, 256, 32, 32)
    color = np.where(flecks > 0.55, 1.0, 0.12) * np.clip(0.4 + 0.25 * height, 0, 1)
    return color, rough, height


#the order seeds them, so add at the end
TEXTURES = {"croc": croc, "brushed": brushed, "woven": weave, "tolex": tolex, "tweed": tweed,
            "vinyl": vinyl, "saltpepper": salt_and_pepper}

#material name: the texture its file names, none when the window gives it one,
#and the size of one tile in model units
MATERIALS = {
    "tolex_croc": ("croc", (1.8, 1.8)),
    "tolex_grain": ("tolex", (1.8, 1.8)),
    "plate_brushed": ("brushed", (4.0, 1.0)),
    "covering": (None, (1.8, 1.8)),
    "cloth": (None, (0.64, 0.64)),
}


def file_name(texture, kind):
    return f"studio3d_tex_{texture}_{kind}.png"


def tile_of(material_name):
    entry = MATERIALS.get(material_name.split(".")[0])
    return entry[1] if entry else None


def write_all(directory):
    for seed, (name, make) in enumerate(TEXTURES.items()):
        color, rough, height = make(np.random.default_rng(seed + 1))
        #the height is in pixels; the normal leans away from where it rises
        slope_u = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) / 2
        slope_v = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) / 2
        normal = np.dstack((-slope_u, -slope_v, np.ones_like(height)))
        normal /= np.linalg.norm(normal, axis=-1, keepdims=True)

        srgb = np.where(color <= 0.0031308, color * 12.92, 1.055 * np.clip(color, 0, 1) ** (1 / 2.4) - 0.055)
        #glTF reads the roughness from green and the metal from blue
        rough_metal = np.dstack((np.ones_like(rough), rough, np.ones_like(rough)))
        images = (np.dstack((srgb,) * 3), rough_metal, normal * 0.5 + 0.5)
        for kind, image in zip(KINDS, images):
            write_png(os.path.join(directory, file_name(name, kind)),
                      (np.clip(image, 0, 1) * 255 + 0.5).astype(np.uint8))


def attach(path):
    """Makes the materials of a GLB file name their textures, which lie beside it."""
    with open(path, "rb") as glb:
        data = glb.read()
    length = struct.unpack_from("<I", data, 12)[0]
    document, binary = json.loads(data[20:20 + length]), data[20 + length:]

    images, textures = document.setdefault("images", []), document.setdefault("textures", [])

    def texture(uri):
        for index, image in enumerate(images):
            if image.get("uri") == uri:
                return {"index": index}
        images.append({"uri": uri})
        textures.append({"source": len(images) - 1})
        return {"index": len(textures) - 1}

    for material in document["materials"]:
        name = material["name"].split(".")[0]
        used = MATERIALS.get(name, (None,))[0]
        if not used:
            continue
        pbr = material.setdefault("pbrMetallicRoughness", {})
        pbr["roughnessFactor"] = 1
        pbr["baseColorTexture"] = texture(file_name(used, "color"))
        pbr["metallicRoughnessTexture"] = texture(file_name(used, "rough"))
        material["normalTexture"] = texture(file_name(used, "normal"))
    if not images:
        return

    text = json.dumps(document, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    with open(path, "wb") as glb:
        glb.write(struct.pack("<4sII", b"glTF", 2, 20 + len(text) + len(binary))
                  + struct.pack("<I4s", len(text), b"JSON") + text + binary)
