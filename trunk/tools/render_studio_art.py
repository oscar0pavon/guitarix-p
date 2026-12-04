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

"""Renders the studio window artwork.

blender -b -P tools/render_studio_art.py -- OUTPUT_DIR [knob|head|front|speakers|pedal]...

Coordinates are those of the window canvas: x to the right, y downwards.
"""
import math
import os
import sys
import tempfile

import bpy
import numpy as np

CANVAS_W, CANVAS_H = 1000, 780
KNOB_CELL, KNOB_RADIUS, KNOB_FRAMES = 80, 30, 101
START_ANGLE, SWEEP_ANGLE = 0.75 * math.pi, 1.5 * math.pi
PIXELS_PER_UNIT = 2
UNIT = 0.01


def at(x, y, z=0):
    return (x * UNIT, -y * UNIT, z * UNIT)


def material(name, color, roughness=0.5, metallic=0.0):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (*color, 1)
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    return mat


def add_noise(mat, scale, strength, stretch=(1, 1, 1), colors=None):
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    bsdf = nodes["Principled BSDF"]
    coords = nodes.new("ShaderNodeNewGeometry")
    mapping = nodes.new("ShaderNodeMapping")
    mapping.inputs["Scale"].default_value = stretch
    noise = nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = scale
    noise.inputs["Detail"].default_value = 2
    bump = nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = strength
    bump.inputs["Distance"].default_value = 0.03
    links.new(coords.outputs["Position"], mapping.inputs["Vector"])
    links.new(mapping.outputs["Vector"], noise.inputs["Vector"])
    links.new(noise.outputs["Fac"], bump.inputs["Height"])
    links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    if colors:
        ramp = nodes.new("ShaderNodeValToRGB")
        for element, position, color in zip(ramp.color_ramp.elements, (0.35, 0.65), colors):
            element.position = position
            element.color = (*color, 1)
        links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
        links.new(ramp.outputs["Color"], bsdf.inputs["Base Color"])
    return mat


def finish(obj, mat, bevel=0, smooth=True):
    obj.data.materials.append(mat)
    if bevel:
        modifier = obj.modifiers.new("bevel", "BEVEL")
        modifier.width = bevel * UNIT
        modifier.segments = 5
    if smooth and hasattr(obj.data, "polygons"):
        for polygon in obj.data.polygons:
            polygon.use_smooth = True
    return obj


def box(x1, y1, x2, y2, z1, z2, mat, bevel=2):
    bpy.ops.mesh.primitive_cube_add(size=1, location=at((x1 + x2) / 2, (y1 + y2) / 2, (z1 + z2) / 2))
    obj = bpy.context.object
    obj.scale = ((x2 - x1) * UNIT, (y2 - y1) * UNIT, (z2 - z1) * UNIT)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return finish(obj, mat, bevel, smooth=False)


def cylinder(x, y, z1, z2, radius, mat, bevel=1, vertices=96):
    bpy.ops.mesh.primitive_cylinder_add(
        vertices=vertices, radius=radius * UNIT, depth=(z2 - z1) * UNIT, location=at(x, y, (z1 + z2) / 2))
    obj = finish(bpy.context.object, mat, bevel)
    obj.data.set_sharp_from_angle(angle=math.radians(35))
    return obj


def torus(x, y, z, major, minor, mat):
    bpy.ops.mesh.primitive_torus_add(
        major_radius=major * UNIT, minor_radius=minor * UNIT,
        major_segments=96, minor_segments=24, location=at(x, y, z))
    return finish(bpy.context.object, mat)


def tube(points, radius, mat):
    curve = bpy.data.curves.new("tube", "CURVE")
    curve.dimensions = "3D"
    curve.bevel_depth = radius * UNIT
    curve.use_fill_caps = True
    spline = curve.splines.new("BEZIER")
    spline.bezier_points.add(len(points) - 1)
    for point, position in zip(spline.bezier_points, points):
        point.co = at(*position)
        point.handle_left_type = point.handle_right_type = "AUTO"
    obj = bpy.data.objects.new("tube", curve)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(mat)
    return obj


def text(body, x, y, z, size, mat):
    curve = bpy.data.curves.new("text", "FONT")
    curve.body = body
    curve.size = size * UNIT
    curve.align_x = "CENTER"
    curve.align_y = "CENTER"
    curve.shear = 0.3
    curve.extrude = 2 * UNIT
    curve.bevel_depth = 0.7 * UNIT
    curve.offset = 0.4 * UNIT
    obj = bpy.data.objects.new("text", curve)
    obj.location = at(x, y, z)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(mat)
    return obj


def sun(rotation, strength, angle):
    light = bpy.data.lights.new("sun", "SUN")
    light.energy = strength
    light.angle = angle
    obj = bpy.data.objects.new("sun", light)
    obj.rotation_euler = rotation
    bpy.context.collection.objects.link(obj)


def new_scene(width, height, samples):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = samples
    scene.cycles.use_denoising = True
    scene.render.resolution_x = width * PIXELS_PER_UNIT
    scene.render.resolution_y = height * PIXELS_PER_UNIT
    scene.render.film_transparent = True
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "Standard"

    camera = bpy.data.cameras.new("camera")
    camera.type = "ORTHO"
    camera.ortho_scale = max(width, height) * UNIT
    obj = bpy.data.objects.new("camera", camera)
    obj.location = at(width / 2, height / 2, 2000)
    bpy.context.collection.objects.link(obj)
    scene.camera = obj

    world = bpy.data.worlds.new("world")
    world.use_nodes = True
    background = world.node_tree.nodes["Background"]
    background.inputs["Color"].default_value = (0.8, 0.82, 0.85, 1)
    background.inputs["Strength"].default_value = 0.35
    scene.world = world
    sun((math.radians(-48), math.radians(-28), 0), 3.0, math.radians(18))
    sun((math.radians(20), math.radians(45), 0), 0.8, math.radians(40))
    return scene


def render(scene, path):
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


def screw(x, y, z, chrome, dark):
    cylinder(x, y, z, z + 4, 6, chrome, bevel=2)
    box(x - 4, y - 1, x + 4, y + 1, z + 3, z + 4.3, dark, bevel=0)


def corner_protector(x, y, dx, dy, z, chrome, dark):
    box(min(x, x + 40 * dx), min(y, y + 14 * dy), max(x, x + 40 * dx), max(y, y + 14 * dy), z, z + 5, chrome)
    box(min(x, x + 14 * dx), min(y, y + 40 * dy), max(x, x + 14 * dx), max(y, y + 40 * dy), z, z + 5, chrome)
    screw(x + 8 * dx, y + 8 * dy, z + 5, chrome, dark)


def cabinet_shell(x1, y1, x2, y2, depth, window, tolex, piping, chrome, dark):
    left, top, right, bottom = window
    box(x1, y1, x2, top, -80, depth, tolex, bevel=14)
    box(x1, bottom, x2, y2, -80, depth, tolex, bevel=14)
    box(x1, top - 14, left, bottom + 14, -80, depth - 0.5, tolex, bevel=6)
    box(right, top - 14, x2, bottom + 14, -80, depth - 0.5, tolex, bevel=6)
    corners = [(left, top), (right, top), (right, bottom), (left, bottom)]
    for (ax, ay), (bx, by) in zip(corners, corners[1:] + corners[:1]):
        tube([(ax, ay, depth - 2), (bx, by, depth - 2)], 3.5, piping)
    for x, dx in ((x1, 1), (x2, -1)):
        for y, dy in ((y1, 1), (y2, -1)):
            corner_protector(x, y, dx, dy, depth - 1, chrome, dark)


def weave(x1, y1, x2, y2, z, pitch, mat_a, mat_b, thickness=0.2):
    for index, y in enumerate(np.arange(y1, y2, pitch)):
        tube([(x1, y, z + (index % 2)), (x2, y, z + (index % 2))], pitch * thickness, mat_a)
    for index, x in enumerate(np.arange(x1, x2, pitch)):
        tube([(x, y1, z + 1 - (index % 2)), (x, y2, z + 1 - (index % 2))], pitch * thickness, mat_b)


def speaker(x, y, radius, paper, rubber, chrome, dark):
    torus(x, y, -22, radius, 11, rubber)
    for step in range(9):
        torus(x, y, -26 - step * 3, radius * (0.9 - step * 0.07), radius * 0.04, paper)
    bpy.ops.mesh.primitive_uv_sphere_add(
        segments=64, ring_count=32, radius=radius * 0.3 * UNIT, location=at(x, y, -52))
    finish(bpy.context.object, chrome)
    for corner in range(4):
        a = math.pi / 4 + corner * math.pi / 2
        screw(x + (radius + 14) * math.cos(a), y + (radius + 14) * math.sin(a), -20, chrome, dark)


def hex_mesh(x1, y1, x2, y2, z, radius, mat):
    curve = bpy.data.curves.new("mesh", "CURVE")
    curve.dimensions = "3D"
    curve.bevel_depth = radius * 0.2 * UNIT
    column = radius * math.sqrt(3)
    for row, y in enumerate(np.arange(y1 + radius, y2 - radius * 0.5, radius * 1.5)):
        for x in np.arange(x1 + column / 2 * (1 + row % 2), x2 - column / 2, column):
            spline = curve.splines.new("POLY")
            spline.points.add(5)
            for corner, point in enumerate(spline.points):
                a = math.pi / 3 * corner + math.pi / 6
                point.co = (*at(x + radius * math.cos(a), y + radius * math.sin(a), z), 1)
            spline.use_cyclic_u = True
    obj = bpy.data.objects.new("mesh", curve)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(mat)


def glow(x, y, width, height, z, color):
    for step in range(12):
        shrink = 1 - step / 13
        mat = material("glow", (0, 0, 0), 1)
        bsdf = mat.node_tree.nodes["Principled BSDF"]
        bsdf.inputs["Emission Color"].default_value = (*color, 1)
        bsdf.inputs["Emission Strength"].default_value = 0.06 + step * 0.07
        bpy.ops.mesh.primitive_circle_add(vertices=96, radius=UNIT, fill_type="NGON", location=at(x, y, z + step * 0.2))
        bpy.context.object.scale = (width / 2 * shrink, height / 2 * shrink, 1)
        bpy.context.object.data.materials.append(mat)


def tolex_material(color):
    return add_noise(material("tolex", color, 0.42), 22, 0.9)


def tweed_material():
    colors = ((0.23, 0.13, 0.035), (0.52, 0.36, 0.13))
    return add_noise(material("tweed", colors[1], 0.7), 9, 0.6, (3, 0.35, 1), colors)


STYLES = {
    "clean": dict(name="CRYSTAL CLEAN", covering=(0.012, 0.012, 0.014), piping=(0.5, 0.5, 0.52),
                  plate=(0.50, 0.42, 0.30), cloth=(0.30, 0.31, 0.33), thread=(0.09, 0.09, 0.10), jewel=(0.01, 0.03, 0.18)),
    "blues": dict(name="VINTAGE BLUES", covering=None, piping=(0.12, 0.06, 0.025),
                  plate=(0.55, 0.52, 0.45), cloth=(0.17, 0.07, 0.025), thread=(0.30, 0.17, 0.06), jewel=(0.2, 0.06, 0.002)),
    "rock": dict(name="CLASSIC ROCK", covering=(0.012, 0.012, 0.013), piping=(0.62, 0.56, 0.42),
                 plate=(0.62, 0.45, 0.19), cloth=(0.20, 0.15, 0.08), thread=(0.035, 0.03, 0.025), jewel=(0.18, 0.005, 0.005)),
    "metal": dict(name="MODERN METAL", covering=(0.006, 0.006, 0.007), piping=(0.25, 0.008, 0.006),
                  plate=(0.025, 0.025, 0.028), cloth=None, thread=(0.012, 0.012, 0.012), jewel=(0.18, 0.005, 0.005)),
    "rhythm": dict(name="COMBO RHYTHM", covering=(0.009, 0.009, 0.010), piping=(0.55, 0.55, 0.57),
                   plate=(0.55, 0.56, 0.58), cloth=(0.035, 0.035, 0.038), thread=(0.011, 0.011, 0.012), jewel=(0.2, 0.06, 0.002)),
}


NAM_COLORS = {
    "black": (0.008, 0.008, 0.009),
    "white": (0.65, 0.64, 0.60),
    "red": (0.22, 0.008, 0.008),
    "blue": (0.008, 0.045, 0.22),
    "green": (0.008, 0.12, 0.045),
    "orange": (0.65, 0.16, 0.004),
}
NAM_STYLES = {
    f"nam_{key}": dict(name="NAM CAPTURE", covering=color, piping=(0.6, 0.6, 0.62), plate=(0.025, 0.025, 0.028),
                       cloth=(0.07, 0.07, 0.075), thread=(0.015, 0.015, 0.016), jewel=(0.12, 0.12, 0.13))
    for key, color in NAM_COLORS.items()
}


def materials(style):
    return dict(
        covering=tweed_material() if style["covering"] is None else tolex_material(style["covering"]),
        piping=material("piping", style["piping"], 0.35),
        chrome=material("chrome", (0.72, 0.72, 0.74), 0.18, 1.0),
        dark=material("dark", (0.008, 0.008, 0.008), 0.7),
        rubber=material("rubber", (0.015, 0.015, 0.015), 0.35),
        cloth=material("cloth", style["cloth"] or (0.05, 0.05, 0.05), 0.8),
        thread=material("thread", style["thread"], 0.7),
    )


def build_head(style):
    m = materials(style)
    chrome, dark, rubber = m["chrome"], m["dark"], m["rubber"]
    plate = add_noise(material("plate", style["plate"], 0.34, 1.0), 3, 0.25, (0.04, 18, 18))
    jewel = material("jewel", style["jewel"], 0.08)

    cabinet_shell(40, 30, 960, 360, 40, (75, 62, 925, 220), m["covering"], m["piping"], chrome, dark)
    box(70, 58, 930, 224, -60, -12, dark)
    if style["cloth"] is None:
        glow(500, 141, 760, 190, -10, (1.0, 0.025, 0.008))
        hex_mesh(75, 62, 925, 220, -2, 9, material("steel", (0.03, 0.03, 0.033), 0.35, 1.0))
    else:
        weave(75, 62, 925, 220, -2, 6, m["cloth"], m["thread"])
    text("Guitarix", 500, 128, 14, 88, chrome)
    box(405, 174, 595, 204, 2, 10, dark, bevel=3)
    text(style["name"], 500, 189, 11, 17, chrome)

    box(62, 232, 938, 344, 38, 45, plate, bevel=2)
    if style is STYLES["clean"]:
        wood = add_noise(material("wood", (0.16, 0.07, 0.025), 0.35), 5, 0.2, (0.03, 3, 3),
                         ((0.05, 0.018, 0.006), (0.24, 0.11, 0.04)))
        box(62, 330, 938, 346, 44, 50, wood, bevel=3)
    for x in (88, 912):
        for y in (244, 320 if style is STYLES["clean"] else 332):
            screw(x, y, 44, chrome, dark)
    cylinder(110, 298, 44, 50, 19, chrome, bevel=2, vertices=6)
    cylinder(110, 298, 50, 60, 13, chrome, bevel=3)
    cylinder(887, 298, 44, 52, 17, chrome, bevel=3)
    bpy.ops.mesh.primitive_uv_sphere_add(radius=12 * UNIT, location=at(887, 298, 52))
    finish(bpy.context.object, jewel)

    for x in (390, 610):
        box(x - 22, 18, x + 22, 36, 0, 22, chrome, bevel=5)
    tube([(390, 24, 18), (420, 8, 28), (500, 6, 30), (580, 8, 28), (610, 24, 18)], 9, rubber)

    cylinder(110, 298, 58, 96, 12, chrome, bevel=3)
    cylinder(110, 298, 94, 108, 8, rubber, bevel=3)
    tube([(110, 298, 104), (106, 322, 112), (86, 362, 92), (45, 390, 62), (-30, 402, 50)], 7, rubber)


def build_front(style):
    m = materials(style)
    cabinet_shell(20, 366, 980, 760, 30, (62, 408, 938, 718), m["covering"], m["piping"], m["chrome"], m["dark"])
    cloth = m["thread"] if style["cloth"] is None else m["cloth"]
    weave(62, 408, 938, 718, 0, 9, cloth, m["thread"], thickness=0.11)
    text("Guitarix", 500, 739, 33, 30, m["chrome"])
    for x in (110, 890):
        box(x - 35, 756, x + 35, 776, -40, 10, m["rubber"], bevel=6)


SPEAKERS = {
    "1x12": (135, [(500, 563)]),
    "2x10": (112, [(320, 563), (680, 563)]),
    "2x12": (140, [(285, 563), (715, 563)]),
    "4x10": (98, [(178, 563), (393, 563), (607, 563), (822, 563)]),
    "4x12": (70, [(355, 485), (645, 485), (355, 641), (645, 641)]),
}


def build_speakers(layout):
    radius, positions = SPEAKERS[layout]
    chrome = material("chrome", (0.72, 0.72, 0.74), 0.3, 1.0)
    dark = material("dark", (0.008, 0.008, 0.008), 0.7)
    baffle = material("baffle", (0.012, 0.012, 0.013), 0.8)
    paper = material("paper", (0.11, 0.095, 0.075), 0.65)
    rubber = material("rubber", (0.05, 0.05, 0.05), 0.3)
    box(55, 400, 945, 726, -90, -70, baffle)
    for x, y in positions:
        speaker(x, y, radius, paper, rubber, chrome, dark)


KNOBS = {
    "clean": dict(skirt=(0.020, 0.012, 0.008), body=(0.62, 0.63, 0.66), metal=1.0, ridges=24),
    "rock": dict(skirt=(0.006, 0.006, 0.007), body=(0.70, 0.68, 0.62), metal=1.0, ridges=24),
    "metal": dict(skirt=(0.008, 0.008, 0.009), body=(0.010, 0.010, 0.012), metal=0.0, ridges=30),
    "rhythm": dict(skirt=(0.008, 0.008, 0.009), body=(0.55, 0.56, 0.58), metal=1.0, ridges=36),
    "nam": dict(skirt=(0.008, 0.008, 0.009), body=(0.62, 0.63, 0.66), metal=1.0, ridges=30),
}


def build_pointer_knob(center):
    bakelite = material("bakelite", (0.006, 0.006, 0.007), 0.22)
    aluminium = add_noise(material("aluminium", (0.78, 0.76, 0.72), 0.28, 1.0), 40, 0.12)
    white = material("white", (0.85, 0.83, 0.76), 0.4)
    parts = [
        cylinder(center, center, 1, 7, KNOB_RADIUS, bakelite, bevel=3),
        cylinder(center, center, 7, 27, KNOB_RADIUS * 0.72, bakelite, bevel=4),
        cylinder(center, center, 27, 30, KNOB_RADIUS * 0.50, aluminium, bevel=1.5),
    ]
    for index in range(18):
        a = 2 * math.pi * index / 18
        r = KNOB_RADIUS * 0.72
        parts.append(cylinder(center + r * math.cos(a), center + r * math.sin(a), 7, 25, 2.2, bakelite))
    parts.append(box(center + 5, center - 1.6, center + KNOB_RADIUS * 0.96, center + 1.6, 6, 8.5, white, bevel=1))
    parts.append(box(center + 2, center - 1.3, center + KNOB_RADIUS * 0.46, center + 1.3, 29, 30.6, bakelite, bevel=0.5))
    return parts


def build_dot_knob(center, look):
    skirt = material("skirt", look["skirt"], 0.3)
    body = add_noise(material("body", look["body"], 0.3, look["metal"]), 40, 0.12)
    dot = material("dot", (0.01, 0.01, 0.01) if look["metal"] else (0.9, 0.9, 0.88), 0.4)
    parts = [
        cylinder(center, center, 1, 22, KNOB_RADIUS * 0.94, skirt, bevel=3),
        cylinder(center, center, 22, 29, KNOB_RADIUS * 0.68, body, bevel=2.5),
        cylinder(center + KNOB_RADIUS * 0.43, center, 29, 30, KNOB_RADIUS * 0.12, dot, bevel=0.3),
    ]
    for index in range(look["ridges"]):
        a = 2 * math.pi * index / look["ridges"]
        r = KNOB_RADIUS * 0.93
        parts.append(cylinder(center + r * math.cos(a), center + r * math.sin(a), 1, 20, 1.7, skirt))
    return parts


def build_knob(key):
    center = KNOB_CELL / 2
    bpy.ops.mesh.primitive_plane_add(size=4 * KNOB_CELL * UNIT, location=at(center, center, 0))
    bpy.context.object.is_shadow_catcher = True
    parts = build_dot_knob(center, KNOBS[key]) if key in KNOBS else build_pointer_knob(center)

    pivot = bpy.data.objects.new("pivot", None)
    pivot.location = at(center, center, 0)
    bpy.context.collection.objects.link(pivot)
    bpy.context.view_layer.update()
    for part in parts:
        part.parent = pivot
        part.matrix_parent_inverse = pivot.matrix_world.inverted()
    return pivot


def shadow_fade(size):
    axis = (np.arange(size) + 0.5) / PIXELS_PER_UNIT - KNOB_CELL / 2
    distance = np.hypot(*np.meshgrid(axis, axis))
    edge = KNOB_CELL / 2
    return np.clip((edge - distance) / (edge - KNOB_RADIUS - 1), 0, 1).astype(np.float32)


def render_knob_strip(path, key):
    scene = new_scene(KNOB_CELL, KNOB_CELL, 48)
    pivot = build_knob(key)
    size = KNOB_CELL * PIXELS_PER_UNIT
    strip = np.zeros((size, size * KNOB_FRAMES, 4), dtype=np.float32)
    with tempfile.TemporaryDirectory() as directory:
        frame_path = os.path.join(directory, "frame.png")
        for frame in range(KNOB_FRAMES):
            pivot.rotation_euler.z = -(START_ANGLE + SWEEP_ANGLE * frame / (KNOB_FRAMES - 1))
            render(scene, frame_path)
            image = bpy.data.images.load(frame_path)
            pixels = np.empty(size * size * 4, dtype=np.float32)
            image.pixels.foreach_get(pixels)
            strip[:, frame * size:(frame + 1) * size] = pixels.reshape(size, size, 4)
            bpy.data.images.remove(image)
    strip[:, :, 3] *= np.tile(shadow_fade(size), (1, KNOB_FRAMES))
    result = bpy.data.images.new("strip", size * KNOB_FRAMES, size, alpha=True)
    result.pixels.foreach_set(strip.ravel())
    result.filepath_raw = path
    result.file_format = "PNG"
    result.save()


PEDALS = {
    "od": (0.045, 0.16, 0.075),
    "dist": (0.17, 0.028, 0.022),
}


def build_pedal(color):
    paint = add_noise(material("paint", color, 0.38, 0.5), 60, 0.1)
    chrome = material("chrome", (0.72, 0.72, 0.74), 0.2, 1.0)
    dark = material("dark", (0.008, 0.008, 0.008), 0.7)
    box(12, 12, 178, 368, -30, 20, paint, bevel=14)
    for x in (27, 163):
        for y in (27, 353):
            screw(x, y, 19, chrome, dark)
    cylinder(95, 285, 18, 27, 27, chrome, bevel=2, vertices=6)
    cylinder(95, 285, 27, 35, 20, chrome, bevel=3)
    cylinder(95, 285, 35, 46, 13, chrome, bevel=5)
    cylinder(142, 285, 18, 24, 8, chrome, bevel=2)
    cylinder(142, 285, 24, 26, 5, dark, bevel=1)


def render_canvas(path, build, argument, size=(CANVAS_W, CANVAS_H)):
    scene = new_scene(*size, 96)
    build(argument)
    render(scene, path)


def main():
    arguments = sys.argv[sys.argv.index("--") + 1:]
    output = os.path.abspath(arguments[0])
    parts = ["knob", "head", "front", "speakers", "pedal"]
    wanted = [a for a in arguments[1:] if a in parts] or parts
    only = [a for a in arguments[1:] if a not in parts]

    def selected(keys):
        return [key for key in keys if not only or key in only]

    if "knob" in wanted:
        for key in selected([*STYLES, "nam"]):
            render_knob_strip(os.path.join(output, f"studio_knob_{key}.png"), key)
    for part, build, variants in (("head", build_head, {**STYLES, **NAM_STYLES}), ("front", build_front, {**STYLES, **NAM_STYLES}),
                                  ("speakers", build_speakers, {key: key for key in SPEAKERS})):
        if part in wanted:
            for key in selected(variants):
                render_canvas(os.path.join(output, f"studio_{part}_{key}.png"), build, variants[key])
    if "pedal" in wanted:
        for key in selected(PEDALS):
            render_canvas(os.path.join(output, f"studio_pedal_{key}.png"), build_pedal, PEDALS[key], (190, 380))


if __name__ == "__main__":
    main()
