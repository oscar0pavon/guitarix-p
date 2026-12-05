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

"""Exports the models, knob layouts and lights of the pengine window.

blender -b -P tools/export_studio_models.py -- OUTPUT_DIR

The models are Z up and face -Y, with 100 canvas units to one unit.
"""
import math
import os
import sys

import bpy
import mathutils
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import studio_shapes as art
import studio_textures as textures

KNOB_Y, PLATE_Z = 298, 45
#first knob and the distance between knobs
FULL_ROW, SIMPLE_ROW = (192, 89), (325, 115)
#the knobs of each head, as in gx_knob_panel.cpp: the id the window knows and the name shown
SIMPLE = (("gain", "GAIN"), ("bass", "BASS"), ("mid", "MID"), ("treble", "TREBLE"), ("output", "OUTPUT"))
FULL = SIMPLE[:4] + (("master", "MASTER"), ("presence", "PRESENCE"), ("depth", "DEPTH"), ("output", "OUTPUT"))
CAPTURE = SIMPLE[:4] + (("presence", "PRESENCE"), ("depth", "DEPTH"), ("output", "OUTPUT"))
HIGH_GAIN = (("gain", "GAIN"), ("low", "LOW"), ("hg_mid", "MID"), ("high", "HIGH"), ("post", "POST"),
             ("resonance", "RESONANCE"), ("hg_presence", "PRESENCE"), ("output", "OUTPUT"))
RECTIFIER = (("gain", "GAIN"), ("rect_bass", "BASS"), ("rect_mid", "MID"), ("rect_treble", "TREBLE"),
             ("rect_master", "MASTER"), ("rect_presence", "PRESENCE"), ("output", "OUTPUT"))
TRIPLE = (("gain", "GAIN"), ("tri_bass", "LOW"), ("tri_mid", "MID"), ("tri_treble", "HIGH"), ("tri_master", "VOLUME"),
          ("tri_presence", "PRESENCE"), ("tri_resonance", "RESONANCE"), ("output", "OUTPUT"))
#amp: look, knobs and their row
AMPS = {
    "clean": ("clean", SIMPLE, SIMPLE_ROW),
    "blues": ("blues", FULL, FULL_ROW),
    "rock": ("rock", FULL, FULL_ROW),
    "metal": ("metal", FULL, FULL_ROW),
    "nam": ("nam_black", CAPTURE, FULL_ROW),
    "highgain": ("highgain", HIGH_GAIN, FULL_ROW),
    "rhythm": ("rhythm", HIGH_GAIN, FULL_ROW),
    "recto": ("recto", RECTIFIER, (236, 89)),
    "triple": ("triple", TRIPLE, FULL_ROW),
}
KNOB_RADIUS = 29
KNOB_SCALE = KNOB_RADIUS / art.KNOB_RADIUS
SCALE_DOTS, SCALE_RADIUS, DOT_RADIUS = 7, 1.34 * KNOB_RADIUS, KNOB_RADIUS / 13
DARK_INK, LIGHT_INK = (0.006, 0.005, 0.004), (0.8, 0.76, 0.69)
PRINT_Z = PLATE_Z + 0.3
BEVEL_SEGMENTS = 2
#of a box that rounds its edges smoothly
ROUND_SEGMENTS = 4
PANORAMA_W, PANORAMA_H = 256, 128
TOWARD_LAMP = (-0.35, -0.75, 0.55)


def empty_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def simplify():
    for obj in bpy.context.scene.objects:
        for modifier in obj.modifiers:
            if modifier.type == "BEVEL":
                modifier.segments = ROUND_SEGMENTS if obj.get("rounded") else BEVEL_SEGMENTS
        if obj.type == "CURVE":
            obj.data.bevel_resolution = 1
            obj.data.resolution_u = 1 if obj.data.splines[0].type == "POLY" or len(obj.data.splines[0].bezier_points) == 2 else 8
        if obj.type == "FONT":
            obj.data.resolution_u = 4
            obj.data.bevel_resolution = 1


def map_textures(mesh):
    """Lays each textured face flat along the axis it looks down, in tiles."""
    while mesh.uv_layers:
        mesh.uv_layers.remove(mesh.uv_layers[0])
    layer = mesh.uv_layers.new(name="UVMap")
    for face in mesh.polygons:
        tile = textures.tile_of(mesh.materials[face.material_index].name)
        if not tile:
            continue
        axis = max(range(3), key=lambda i: abs(face.normal[i]))
        u, v = ((1, 2), (0, 2), (0, 1))[axis]
        for loop in face.loop_indices:
            position = mesh.vertices[mesh.loops[loop].vertex_index].co
            #the exporter turns v upside down, for the image to read from the top
            layer.data[loop].uv = (position[u] / tile[0], position[v] / tile[1])


def export(path):
    simplify()
    bpy.ops.object.select_all(action="SELECT")
    bpy.context.view_layer.objects.active = bpy.context.selected_objects[0]
    bpy.ops.object.convert(target="MESH")
    stand_up = mathutils.Matrix.Rotation(math.pi / 2, 4, "X")
    bpy.context.view_layer.update()
    for obj in bpy.context.selected_objects:
        obj.data.transform(stand_up @ obj.matrix_world)
        obj.matrix_world = mathutils.Matrix.Identity(4)
    bpy.ops.object.join()
    map_textures(bpy.context.object.data)
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_yup=False,
                              export_texcoords=True, export_normals=True, export_animations=False)
    textures.attach(path)
    print(path, len(bpy.context.object.data.vertices), "vertices")


def print_scale(x, ink):
    for dot in range(SCALE_DOTS):
        angle = art.START_ANGLE + art.SWEEP_ANGLE * dot / (SCALE_DOTS - 1)
        bpy.ops.mesh.primitive_circle_add(
            vertices=12, radius=DOT_RADIUS * art.UNIT, fill_type="NGON",
            location=art.at(x + SCALE_RADIUS * math.cos(angle), KNOB_Y + SCALE_RADIUS * math.sin(angle), PRINT_Z))
        bpy.context.object.data.materials.append(ink)


def knob_positions(amp):
    _, knobs, (first, spacing) = AMPS[amp]
    return [(name, label, first + index * spacing) for index, (name, label) in enumerate(knobs)]


def is_dark(color):
    return sum(color) / 3 < 0.1


def flatten_colors():
    """glTF has no node colors: a color made by noise becomes the middle of its ramp."""
    for mat in bpy.data.materials:
        color = mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"]
        if color.is_linked:
            ramp = color.links[0].from_node.color_ramp.elements
            color.default_value = [sum(values) / len(ramp) for values in zip(*(e.color for e in ramp))]
            mat.node_tree.links.remove(color.links[0])


def export_head(path, look, amps):
    empty_scene()
    style = {**art.STYLES, **art.NAM_STYLES}[look]
    #build_head compares with the clean style itself to add its wood
    art.build_head(style)
    ink = art.material("ink", LIGHT_INK if is_dark(style["plate"]) else DARK_INK, 0.6)
    for x in sorted({x for amp in amps for _, _, x in knob_positions(amp)}):
        print_scale(x, ink)
    flatten_colors()
    export(path)


def export_knob(path, look):
    empty_scene()
    key = "nam" if look.startswith("nam") else look
    if key in ("metal", "highgain"):
        art.build_chicken_head_knob(0)
    elif key == "recto":
        art.build_chrome_knob(0)
    elif key in art.KNOBS:
        art.build_dot_knob(0, art.KNOBS[key])
    else:
        art.build_pointer_knob(0)
    flatten_colors()
    export(path)


def write_layout(path, amp):
    look = AMPS[amp][0]
    with open(path, "w") as layout:
        layout.write(f"studio3d_head_{look}.glb studio3d_knob_{look}.glb\n")
        for name, label, x in knob_positions(amp):
            layout.write(f"{name} {label} {x * art.UNIT:.4f} {-PLATE_Z * art.UNIT:.4f} {-KNOB_Y * art.UNIT:.4f} {KNOB_SCALE:.4f}\n")


CAB_TOP, CAB_FRONT, CAB_FRAME, CAB_FOOT = 366, 30, 40, 18
CAB_BACK = -310
SLANT_DEGREES = 14
WHITE = (0.65, 0.65, 0.62)
#shape: width, height, corner protectors. gx_cab_materials.c covers them
CABINETS = {
    "slant": (950, 900, "black"),
    "vertical": (640, 840, "black"),
    "wide": (900, 580, "black"),
    "small": (700, 560, "chrome"),
}


def cabinet_part(m, left, right, top, bottom, rails, cloth_top, cloth_bottom):
    """The sides, rails, cloth and piping of a cabinet front between top and bottom."""
    inner_left, inner_right = left + CAB_FRAME, right - CAB_FRAME
    for x1, x2 in ((left, inner_left), (inner_right, right)):
        art.rounded_box(x1, top, x2, bottom, CAB_BACK, CAB_FRONT, m["covering"], bevel=16)
    for y1, y2 in rails:
        art.rounded_box(left + 6, y1, right - 6, y2, CAB_BACK, CAB_FRONT - 0.5, m["covering"], bevel=10)
    art.box(inner_left, cloth_top, inner_right, cloth_bottom, CAB_BACK + 6, -8, m["dark"])
    art.box(inner_left, cloth_top, inner_right, cloth_bottom, -8, 0, m["cloth"], bevel=0)
    for x in (inner_left, inner_right):
        art.tube([(x, cloth_top, CAB_FRONT - 2), (x, cloth_bottom, CAB_FRONT - 2)], 3.5, m["piping"])


def tilt_back(objects, hinge_y):
    """Leans the front above the hinge back and leaves the back upright, so the sides narrow to the top."""
    hinge = mathutils.Vector(art.at(0, hinge_y, CAB_FRONT))
    lean = math.tan(math.radians(SLANT_DEGREES))
    #what is nearer to the front than this leans. Here Y is up and Z is to the front
    behind = CAB_BACK * art.UNIT / 2
    bpy.context.view_layer.update()
    for obj in objects:
        if obj.type == "MESH":
            inverse = obj.matrix_world.inverted()
            for vertex in obj.data.vertices:
                place = obj.matrix_world @ vertex.co
                if place.z > behind:
                    place.z -= (place.y - hinge.y) * lean
                    vertex.co = inverse @ place
        elif obj.type == "CURVE" and obj.name.startswith("tube"):
            for point in obj.data.splines[0].bezier_points:
                for name in ("co", "handle_left", "handle_right"):
                    place = obj.matrix_world @ getattr(point, name)
                    place.z -= (place.y - hinge.y) * lean
                    setattr(point, name, obj.matrix_world.inverted() @ place)
        else:
            turn = (mathutils.Matrix.Translation(hinge) @ mathutils.Matrix.Rotation(-math.radians(SLANT_DEGREES), 4, "X")
                    @ mathutils.Matrix.Translation(-hinge))
            obj.matrix_world = turn @ obj.matrix_world


def side_handle(m, x, side, y):
    """Recessed into the side at x, which faces the way side points."""
    def across(a, b):
        return sorted((x + side * a, x + side * b))
    left, right = across(-2, 3)
    art.box(left, y - 120, right, y + 120, -225, -75, m["dark"], bevel=14)
    left, right = across(2, 10)
    art.box(left, y - 80, right, y + 80, -165, -135, m["chrome"], bevel=5)


def badge(shape, m, y):
    if shape == "vertical":
        art.box(390, y - 26, 610, y + 26, 2, 12, art.material("badge", WHITE, 0.35), bevel=4)
        art.text(art.FORK_NAME, 500, y, 14, 38, m["dark"])
    elif shape == "wide":
        art.box(372, y - 36, 628, y + 36, 2, 9, m["chrome"], bevel=10)
        art.box(380, y - 28, 620, y + 28, 2, 12, m["dark"], bevel=8)
        art.text(art.FORK_NAME, 500, y, 14, 44, m["chrome"])
    else:
        art.text(art.FORK_NAME, 500, y, 12, 70 if shape == "slant" else 50, art.material("script", WHITE, 0.3))


def build_cabinet(shape):
    width, height, corners = CABINETS[shape]
    #white, for the window to paint
    m = dict(covering=art.material("covering", (1, 1, 1), 1), cloth=art.material("cloth", (1, 1, 1), 1),
             piping=art.material("piping", (1, 1, 1), 0.35),
             chrome=art.material("chrome", (0.72, 0.72, 0.74), 0.18, 1.0),
             dark=art.material("dark", (0.008, 0.008, 0.008), 0.7))
    protector = m["chrome"] if corners == "chrome" else art.material("protector", (0.015, 0.015, 0.016), 0.35)
    left, right = 500 - width / 2, 500 + width / 2
    top, bottom = CAB_TOP, CAB_TOP + height
    cloth_top, cloth_bottom = top + CAB_FRAME, bottom - CAB_FRAME
    hinge = top + height * 0.5 if shape == "slant" else top

    def piping_line(y):
        art.tube([(left + CAB_FRAME, y, CAB_FRONT - 2), (right - CAB_FRAME, y, CAB_FRONT - 2)], 3.5, m["piping"])

    def protect(y, dy):
        for x, dx in ((left, 1), (right, -1)):
            art.corner_protector(x, y, dx, dy, CAB_FRONT - 1, protector, m["dark"])

    cabinet_part(m, left, right, hinge, bottom, [(cloth_bottom, bottom)], max(hinge, cloth_top), cloth_bottom)
    piping_line(cloth_bottom)
    protect(bottom, -1)

    before = set(bpy.context.scene.objects)
    if shape == "slant":
        cabinet_part(m, left, right, top, hinge, [(top, cloth_top)], cloth_top, hinge)
        badge(shape, m, top + height * 0.3)
    else:
        art.rounded_box(left + 6, top, right - 6, cloth_top, CAB_BACK, CAB_FRONT - 0.5, m["covering"], bevel=10)
        badge(shape, m, top + height * (0.5 if shape != "small" else 0.3))
    piping_line(cloth_top)
    protect(top, 1)
    if shape == "slant":
        tilt_back(set(bpy.context.scene.objects) - before, hinge)

    for x, side in ((left, -1), (right, 1)):
        side_handle(m, x, side, top + height * 0.58)
    for x in (left + 70, right - 70):
        art.box(x - 30, bottom - 4, x + 30, bottom + CAB_FOOT, CAB_BACK + 30, CAB_BACK + 90, m["dark"], bevel=6)
        art.box(x - 30, bottom - 4, x + 30, bottom + CAB_FOOT, -50, 14, m["dark"], bevel=6)


def export_cabinet(path, shape):
    empty_scene()
    build_cabinet(shape)
    flatten_colors()
    export(path)


#the pedals have a view of their own: name, knobs as in gx_pedal_board.cpp
PEDALS = {
    "od": (("od_drive", "DRIVE"), ("od_level", "LEVEL"), ("od_tone", "TONE")),
    "dist": (("dist_drive", "DIST"), ("dist_level", "LEVEL"), ("dist_high", "HIGH")),
    "delay": (("delay_tempo", "TEMPO"), ("delay_level", "LEVEL"), ("delay_repeats", "REPEAT")),
    "reverb": (("reverb_room", "ROOM"), ("reverb_mix", "MIX"), ("reverb_damp", "DAMP")),
    "comp": (("comp_threshold", "THRESH"), ("comp_ratio", "RATIO"), ("comp_attack", "ATTACK")),
    "boost": (("boost", "BOOST"),),
    "chorus": (("chorus_level", "LEVEL"), ("chorus_rate", "RATE"), ("chorus_mix", "MIX")),
    "trem": (("tremolo_rate", "RATE"), ("tremolo_depth", "DEPTH"), ("tremolo_mix", "MIX")),
}
#the places of the knobs on a pedal, in its own canvas, and the face they sit on
PEDAL_KNOBS, PEDAL_FACE, PEDAL_KNOB_RADIUS = ((55, 85), (135, 85), (95, 180)), 20, 24
#gx_pedals.c finds the footswitch and the lamp from the first knob
#centred on the stack, which keeps them inside its shadow map
PEDAL_X, PEDAL_Y, PEDAL_SCALE, PEDAL_GAP = 243, 398, 1.3, 20


def pedal_point(index, x, y):
    left = PEDAL_X + index * (190 * PEDAL_SCALE + PEDAL_GAP)
    return left + x * PEDAL_SCALE, PEDAL_Y + y * PEDAL_SCALE


def export_pedal(output, index, key):
    empty_scene()
    art.build_pedal(art.PEDALS[key])
    corner = mathutils.Vector(art.at(0, 0, 0))
    place = (mathutils.Matrix.Translation(mathutils.Vector(art.at(*pedal_point(index, 0, 0), 0)))
             @ mathutils.Matrix.Scale(PEDAL_SCALE, 4) @ mathutils.Matrix.Translation(-corner))
    bpy.context.view_layer.update()
    for obj in bpy.context.scene.objects:
        obj.matrix_world = place @ obj.matrix_world
    flatten_colors()
    export(os.path.join(output, f"studio3d_pedal_{key}.glb"))

    with open(os.path.join(output, f"studio3d_pedal_{key}.layout"), "w") as layout:
        layout.write(f"studio3d_pedal_{key}.glb studio3d_knob_pedal.glb\n")
        scale = PEDAL_KNOB_RADIUS * PEDAL_SCALE / art.KNOB_RADIUS
        for (name, label), place_on in zip(PEDALS[key], PEDAL_KNOBS):
            x, y = pedal_point(index, *place_on)
            layout.write(f"{name} {label} {x * art.UNIT:.4f} {-PEDAL_FACE * PEDAL_SCALE * art.UNIT:.4f} "
                         f"{-y * art.UNIT:.4f} {scale:.4f}\n")


#the pedal board of the rig view, in the canvas of a pedal and about its centre.
#BOARD_SLOT is the distance between pedals and BOARD_ROW between its two rows,
#as in gx_amp_scene.c
BOARD_COLUMNS, BOARD_SLOT, BOARD_ROW, BOARD_MARGIN, BOARD_BACK = 4, 230, 520, 60, 30


def export_board(path):
    empty_scene()
    black = art.material("board", (0.012, 0.012, 0.013), 0.55)
    rail = art.material("rail", (0.05, 0.05, 0.055), 0.35, 0.8)
    half = BOARD_COLUMNS * BOARD_SLOT * PEDAL_SCALE / 2 + 20
    reach = BOARD_ROW / 2 + 178 * PEDAL_SCALE + BOARD_MARGIN
    art.box(-half, -reach, half, reach, -BOARD_BACK - 20, -BOARD_BACK, black, bevel=8)
    for y in (-reach + 25, -350, -170, 0, 170, 350, reach - 25):
        art.box(-half, y - 25, half, y + 25, -BOARD_BACK - 20, -BOARD_BACK + 1, rail, bevel=4)
    flatten_colors()
    export(path)


#the tray of the pedal shelf, one world unit each way, which the window stretches
def export_shelf(path):
    empty_scene()
    rim = art.material("shelf_rim", (0.09, 0.09, 0.1), 0.5, 0.6)
    felt = art.material("shelf", (0.006, 0.006, 0.007), 1.0)
    art.box(-50, -50, 50, 50, -4, -2, rim)
    art.box(-49.4, -48.4, 49.4, 48.4, -2, 0, felt)
    flatten_colors()
    export(path)


#cables of the board, in the canvas of a pedal at the size it is placed: x from
#the middle of a gap or from the edge of an end pedal
JACK_Y, JACK_Z, GAP_HALF = -60, -6, 42


def cable_materials():
    return (art.material("cable", (0.01, 0.01, 0.011), 0.45),
            art.material("plug", (0.6, 0.6, 0.63), 0.25, 1.0))


def plug(x, side, rubber, metal):
    """From the jack at x, reaching to the side given."""
    art.box(min(x, x + side * 6), JACK_Y - 9, max(x, x + side * 6), JACK_Y + 9, JACK_Z - 9, JACK_Z + 9, metal, bevel=3)
    left, right = sorted((x + side * 6, x + side * 18))
    art.box(left, JACK_Y - 13, right, JACK_Y + 13, JACK_Z - 11, JACK_Z + 13, rubber, bevel=6)


def export_cable(path, points, plugs):
    empty_scene()
    rubber, metal = cable_materials()
    for x, side in plugs:
        plug(x, side, rubber, metal)
    art.tube(points, 7, rubber)
    flatten_colors()
    export(path)


def export_cables(output):
    y, z = JACK_Y, JACK_Z
    export_cable(os.path.join(output, "studio3d_cable_patch.glb"),
                 [(-26, y, z + 4), (-16, y - 20, z + 16), (-34, y - 110, z + 26), (0, y - 165, z + 28),
                  (34, y - 110, z + 26), (16, y - 20, z + 16), (26, y, z + 4)],
                 ((-GAP_HALF, 1), (GAP_HALF, -1)))
    #from the end of the upper row back to the start of the lower one, between
    #them, about the middle of the board
    end = (BOARD_COLUMNS - 1) / 2 * BOARD_SLOT * PEDAL_SCALE + GAP_HALF + 66
    upper, lower = y - BOARD_ROW / 2, y + BOARD_ROW / 2
    export_cable(os.path.join(output, "studio3d_cable_return.glb"),
                 [(end, upper, z), (end + 24, upper, z), (end + 40, upper + 60, z - 10),
                  (end + 30, -40, z - 20), (end - 60, 0, z - 20), (-end + 60, 0, z - 20),
                  (-end - 30, 40, z - 20), (-end - 40, lower - 60, z - 10), (-end - 24, lower, z),
                  (-end, lower, z)],
                 ((end, 1), (-end, -1)))
    #to the amp on the left, and off the right end, lying on the floor
    for name, side, reach in (("left", -1, 520), ("right", 1, 900)):
        export_cable(os.path.join(output, f"studio3d_cable_{name}.glb"),
                     [(side * x, py, pz) for x, py, pz in
                      ((12, y, z), (45, y, z), (85, y + 40, z - 15), (130, y + 140, z - 35),
                       (260, y + 190, z - 45), (reach, y + 130, z - 45))],
                     ((0, side),))


#the rug the rig view stands on, in world units, its top at height 0
RUG_LEFT, RUG_RIGHT, RUG_FRONT, RUG_BACK = -2.5, 19.0, -5.0, 4.0


def export_rug(path):
    empty_scene()
    pile = art.add_noise(art.material("rug", (0.035, 0.028, 0.025), 1.0), 9, 0.6)
    border = art.material("rug_border", (0.012, 0.009, 0.009), 1.0)
    left, right, front, back = (value / art.UNIT for value in (RUG_LEFT, RUG_RIGHT, RUG_FRONT, RUG_BACK))
    #canvas y grows toward the camera, canvas z too
    art.box(left, 0, right, 8, -back, -front, border, bevel=2)
    art.box(left + 45, -1, right - 45, 7, -back + 45, -front - 45, pile, bevel=1)
    flatten_colors()
    export(path)


def write_panorama(path):
    """A dim studio with one soft lamp in front, up and to the left, as a Radiance file."""
    u = (np.arange(PANORAMA_W) + 0.5) / PANORAMA_W
    v = (np.arange(PANORAMA_H) + 0.5) / PANORAMA_H
    around, height = np.meshgrid((u - 0.5) * 2 * math.pi, np.sin((0.5 - v) * math.pi))
    level = np.sqrt(1 - height ** 2)
    directions = np.stack((np.sin(around) * level, np.cos(around) * level, height), axis=-1)
    lamp = np.array(TOWARD_LAMP) / np.linalg.norm(TOWARD_LAMP)
    softbox = np.clip(directions @ lamp, 0, 1) ** 60
    room = 0.14 + 0.32 * np.clip(height, 0, 1)
    light = room[..., None] * (0.95, 0.97, 1.0) + softbox[..., None] * np.array((7.0, 6.7, 6.2))

    mantissa, exponent = np.frexp(light.max(axis=-1))
    scale = mantissa * 256 / light.max(axis=-1)
    pixels = np.dstack((light * scale[..., None], exponent + 128)).astype(np.uint8)
    with open(path, "wb") as panorama:
        panorama.write(f"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y {PANORAMA_H} +X {PANORAMA_W}\n".encode())
        panorama.write(pixels.tobytes())


def main():
    output = os.path.abspath(sys.argv[sys.argv.index("--") + 1])
    for look in dict.fromkeys(look for look, _, _ in AMPS.values()):
        amps = [amp for amp in AMPS if AMPS[amp][0] == look]
        export_head(os.path.join(output, f"studio3d_head_{look}.glb"), look, amps)
        export_knob(os.path.join(output, f"studio3d_knob_{look}.glb"), look)
    for amp in AMPS:
        write_layout(os.path.join(output, f"studio3d_{amp}.layout"), amp)
    for shape in CABINETS:
        export_cabinet(os.path.join(output, f"studio3d_cab_{shape}.glb"), shape)
    export_knob(os.path.join(output, "studio3d_knob_pedal.glb"), "pedal")
    for index, key in enumerate(PEDALS):
        export_pedal(output, index, key)
    export_board(os.path.join(output, "studio3d_board.glb"))
    export_cables(output)
    export_shelf(os.path.join(output, "studio3d_shelf.glb"))
    export_rug(os.path.join(output, "studio3d_rug.glb"))
    write_panorama(os.path.join(output, "studio3d_lights.hdr"))
    textures.write_all(output)


main()
