"""Builds Voicenator's robot, an old tin can, and writes it as C++ data for the plugin's renderer.

Run headless:
    Blender -b --factory-startup -noaudio -P tools/robot.py -- [--preview OUT.png] [--blend OUT.blend]

Writes src/RobotMesh.h: vertices, triangles with a material, and for each vertex the part it belongs to. The plugin
moves the parts itself (the head rises with the pitch, the lens comes out with the nose, the antenna with the synth),
so the parts carry pivots and axes instead of shape keys. The look follows a ComfyUI concept (variant 4, "old can").

Coordinates in the header: x right, y up, z towards the viewer; the robot is about 3 units tall.
"""

import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HEADER = os.path.join(ROOT, "src", "RobotMesh.h")

# materials: index, name, colour for the preview (the plugin has its own palette, by index)
MATERIALS = [
    ("tin", (0.62, 0.60, 0.56)),
    ("tin_dark", (0.42, 0.41, 0.39)),
    ("graphite", (0.16, 0.16, 0.17)),
    ("brass", (0.72, 0.56, 0.30)),
    ("glass", (0.05, 0.06, 0.07)),
    ("grille", (0.09, 0.09, 0.10)),
    ("light", (0.65, 0.88, 0.29)),
    ("slat0", (0.20, 0.20, 0.21)),
    ("slat1", (0.20, 0.20, 0.21)),
    ("slat2", (0.20, 0.20, 0.21)),
    ("slat3", (0.20, 0.20, 0.21)),
    ("slat4", (0.20, 0.20, 0.21)),
]
M = {name: i for i, (name, _) in enumerate(MATERIALS)}

# parts the plugin moves; the order is the enum in the header
PARTS = ["body", "legs", "neck", "head", "lens", "antenna", "bulb"]
P = {name: i for i, name in enumerate(PARTS)}

verts = []      # Vector, Blender space: x right, -y towards the viewer, z up
faces = []      # (a, b, c, material)
part_of = []    # per vertex
pivots = {}     # part -> (pivot, axis), Blender space
random.seed(4)


def add(bm, material, part, transform=Matrix.Identity(4), shape=None):
    """Adds a bmesh, triangulated, moved by `transform` and then `shape(v) -> v`."""
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    base = len(verts)
    for v in bm.verts:
        p = transform @ v.co
        if shape:
            p = shape(p)
        verts.append(Vector(p))
        part_of.append(part)
    for f in bm.faces:
        a, b, c = (v.index for v in f.verts)
        faces.append((base + a, base + b, base + c, material))
    bm.free()


def sphere(segments, rings, radius):
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segments, v_segments=rings, radius=radius)
    bm.verts.index_update()
    return bm


def ico(subdivisions, radius):
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=subdivisions, radius=radius)
    bm.verts.index_update()
    return bm


def cone(segments, r1, r2, depth):
    """Along +z, from z=0 (r1) to z=depth (r2)."""
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=segments, radius1=r1, radius2=r2, depth=depth)
    bmesh.ops.translate(bm, verts=bm.verts, vec=(0, 0, depth / 2))
    bm.verts.index_update()
    return bm


def torus(major, minor, segments, sides):
    bm = bmesh.new()
    rings = []
    for i in range(segments):
        a = 2 * math.pi * i / segments
        ring = []
        for j in range(sides):
            b = 2 * math.pi * j / sides
            r = major + minor * math.cos(b)
            ring.append(bm.verts.new((r * math.cos(a), minor * math.sin(b), r * math.sin(a))))
        rings.append(ring)
    for i in range(segments):
        for j in range(sides):
            a, b = rings[i][j], rings[(i + 1) % segments][j]
            c, d = rings[(i + 1) % segments][(j + 1) % sides], rings[i][(j + 1) % sides]
            bm.faces.new((a, b, c, d))
    bm.verts.index_update()
    return bm


def aim(direction):
    """Rotation taking +z to `direction`."""
    return Vector((0, 0, 1)).rotation_difference(Vector(direction).normalized()).to_matrix().to_4x4()


def frame(axis, facing):
    """Rotation taking +z to `axis` and +y to `facing` made square to it: for flat parts that face a direction."""
    d = Vector(axis).normalized()
    n = (Vector(facing) - d * Vector(facing).dot(d)).normalized()
    w = n.cross(d)
    return Matrix((w, n, d)).transposed().to_4x4()


def at(x, y, z):
    return Matrix.Translation((x, y, z))


def scale(x, y, z):
    return Matrix.Diagonal((x, y, z, 1))



def box(sx, sy, sz):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=(sx, sy, sz), verts=bm.verts)
    bm.verts.index_update()
    return bm


def can(segments, radius, height, loops):
    """A cylinder from z=0 to z=height with `loops` rings between, so it can dent."""
    bm = cone(segments, radius, radius, height)
    vertical = [e for e in bm.edges if abs(e.verts[0].co.z - e.verts[1].co.z) > height * 0.5]
    bmesh.ops.subdivide_edges(bm, edges=vertical, cuts=loops, use_grid_fill=True)
    bm.verts.index_update()
    return bm


def dented(amount):
    """Pushes points of the side in and out a little: old tin."""
    def shape(p):
        r = math.hypot(p.x, p.y)
        if r < 0.5:
            return p
        k = 1 + random.uniform(-amount, amount * 0.4)
        return Vector((p.x * k, p.y * k, p.z))
    return shape


def toward(axis):
    """Rotation taking +y to `axis`: a ring (the torus lies across y) facing that way."""
    return Vector((0, 1, 0)).rotation_difference(Vector(axis).normalized()).to_matrix().to_4x4()


# --- the body: a dented can on a dark base, two short legs ------------------------------------------------------

BODY_LOW, BODY_HIGH = -0.85, 0.55
add(can(16, 1.0, BODY_HIGH - BODY_LOW, 3), M["tin"], P["body"], at(0, 0, BODY_LOW), dented(0.035))
add(cone(16, 1.04, 1.04, 0.07), M["tin_dark"], P["body"], at(0, 0, BODY_HIGH - 0.02))         # the top rim
add(cone(16, 0.97, 0.9, 0.14), M["graphite"], P["body"], at(0, 0, BODY_LOW - 0.12))          # the base

# the front: a brass frame, a dark grille, five slats that light up with the voice
add(box(0.9, 0.06, 0.56), M["brass"], P["body"], at(0, -0.985, 0.12))
add(box(0.8, 0.06, 0.46), M["grille"], P["body"], at(0, -1.0, 0.12))
for i in range(5):
    add(box(0.68, 0.04, 0.045), M[f"slat{i}"], P["body"], at(0, -1.03, -0.05 + 0.085 * i))
for x in (-0.42, 0.42):
    for z in (-0.13, 0.37):
        add(ico(1, 0.028), M["brass"], P["body"], at(x, -0.99, z))
add(ico(1, 0.075), M["light"], P["body"], at(0, -0.985, -0.42))                            # the green light
add(cone(8, 0.11, 0.11, 0.03), M["graphite"], P["body"], at(0, -0.97, -0.42) @ aim((0, -1, 0)))
for k in range(4):                                                                         # rivets down a seam
    add(ico(1, 0.026), M["brass"], P["body"], at(0.78, -0.62, BODY_LOW + 0.2 + 0.32 * k))

# legs: a strut and a foot each
for x in (-0.48, 0.48):
    add(box(0.18, 0.22, 0.42), M["graphite"], P["legs"], at(x, 0.0, BODY_LOW - 0.33))
    add(ico(1, 0.11), M["tin_dark"], P["legs"], at(x, 0.0, BODY_LOW - 0.16))
    add(box(0.34, 0.5, 0.1), M["graphite"], P["legs"], at(x, -0.08, BODY_LOW - 0.59))
pivots["legs"] = (Vector((0, 0, BODY_LOW)), Vector((0, 0, 1)))
pivots["body"] = (Vector((0, 0, BODY_LOW - 0.65)), Vector((0, 0, 1)))

# --- the neck and the head --------------------------------------------------------------------------------------

add(can(14, 0.62, 0.3, 1), M["graphite"], P["neck"], at(0, 0, BODY_HIGH - 0.15))
pivots["neck"] = (Vector((0, 0, BODY_HIGH)), Vector((0, 0, 1)))

HEAD = Vector((0, 0, BODY_HIGH + 0.08))
dome = sphere(16, 10, 0.98)
bmesh.ops.delete(dome, geom=[v for v in dome.verts if v.co.z < -1e-4], context="VERTS")
dome.verts.index_update()
add(dome, M["tin"], P["head"], at(*HEAD) @ scale(1, 1, 0.95), dented(0.02))
add(cone(16, 1.0, 1.0, 0.06), M["tin_dark"], P["head"], at(*HEAD))                       # the head's rim
pivots["head"] = (HEAD, Vector((0, 0, 1)))

# the eye: one lens in a brass ring, up and to the left on the dome
eye_dir = Vector((-0.42, -1.0, 0.5)).normalized()
eye_at = HEAD + Vector((eye_dir.x * 0.98, eye_dir.y * 0.98, eye_dir.z * 0.98 * 0.95))
add(cone(10, 0.2, 0.2, 0.1), M["graphite"], P["lens"], at(*eye_at) @ aim(eye_dir))         # the barrel
add(torus(0.2, 0.045, 12, 4), M["brass"], P["lens"], at(*(eye_at + eye_dir * 0.1)) @ toward(eye_dir))
add(ico(2, 0.16), M["glass"], P["lens"], at(*(eye_at + eye_dir * 0.08)) @ toward(eye_dir) @ scale(1, 0.45, 1))
add(ico(1, 0.04), M["light"], P["lens"], at(*(eye_at + eye_dir * 0.155 + Vector((0.03, 0, 0.04)))))  # its glint
pivots["lens"] = (eye_at, eye_dir)

# the antenna, up from the right of the dome
ant_base = HEAD + Vector((0.42, 0.12, 0.84))
ant_dir = Vector((0.28, 0.05, 1.0)).normalized()
add(cone(6, 0.06, 0.06, 0.06), M["tin_dark"], P["antenna"], at(*ant_base) @ aim(ant_dir))
add(cone(5, 0.022, 0.016, 0.8), M["tin_dark"], P["antenna"], at(*ant_base) @ aim(ant_dir))
add(ico(1, 0.05), M["light"], P["bulb"], at(*(ant_base + ant_dir * 0.82)))
pivots["antenna"] = (ant_base, ant_dir)
pivots["bulb"] = pivots["antenna"]


# --- out ---------------------------------------------------------------------------------------------------------

def to_view(v):
    """Blender (x right, -y front, z up) to the plugin (x right, y up, z front)."""
    return (v.x, v.z, -v.y)


def write_header():
    lines = [
        "#pragma once",
        "// Generated by tools/robot.py from Blender: do not edit, run the script.",
        "// x right, y up, z towards the viewer.",
        "",
        "namespace robot",
        "{",
        "namespace part { enum { " + ", ".join(p.replace("_", " ").title().replace(" ", "") for p in PARTS)
        + ", count }; }",
        "namespace material { enum { " + ", ".join(n.replace("_", " ").title().replace(" ", "") for n, _ in MATERIALS)
        + ", count }; }",
        "",
        "struct Vertex { float x, y, z; unsigned char part; };",
        "struct Triangle { unsigned short a, b, c; unsigned char material; };",
        "struct Pivot { float x, y, z, ax, ay, az; };",
        "",
        "const Vertex vertices[] = {",
    ]
    for v, part in zip(verts, part_of):
        x, y, z = to_view(v)
        lines.append(f"    {{ {x:.4f}f, {y:.4f}f, {z:.4f}f, {part} }},")
    lines.append("};")
    lines.append("")
    lines.append("const Triangle triangles[] = {")
    for a, b, c, m in faces:
        lines.append(f"    {{ {a}, {b}, {c}, {m} }},")
    lines.append("};")
    lines.append("")
    lines.append("// per part: the point it turns or grows from, and the direction it points")
    lines.append("const Pivot pivots[] = {")
    for name in PARTS:
        p, a = pivots.get(name, (Vector((0, 0, 0)), Vector((0, 0, 1))))
        px, py, pz = to_view(p)
        ax, ay, az = to_view(a)
        lines.append(f"    {{ {px:.4f}f, {py:.4f}f, {pz:.4f}f, {ax:.4f}f, {ay:.4f}f, {az:.4f}f }},   // {name}")
    lines.append("};")
    lines.append("}")
    with open(HEADER, "w") as f:
        f.write("\n".join(lines) + "\n")
    print(f"wrote {HEADER}: {len(verts)} vertices, {len(faces)} triangles")


def preview(path, blend):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    mesh = bpy.data.meshes.new("Voicenator")
    mesh.from_pydata([tuple(v) for v in verts], [], [f[:3] for f in faces])
    for name, colour in MATERIALS:
        mat = bpy.data.materials.new(name)
        mat.diffuse_color = (*colour, 1)
        mesh.materials.append(mat)
    for poly, f in zip(mesh.polygons, faces):
        poly.material_index = f[3]
        poly.use_smooth = False
    obj = bpy.data.objects.new("Voicenator", mesh)
    scene = bpy.context.scene
    scene.collection.objects.link(obj)
    cam = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
    cam.data.lens = 60
    scene.collection.objects.link(cam)
    cam.location = (3.0, -9.0, 1.2)
    cam.rotation_euler = (math.radians(86), 0, math.radians(18))
    scene.camera = cam
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.light = "STUDIO"
    scene.display.shading.color_type = "MATERIAL"
    scene.display.shading.show_cavity = False
    scene.render.resolution_x = 900
    scene.render.resolution_y = 900
    scene.render.film_transparent = False
    scene.world = bpy.data.worlds.new("World")
    scene.display.shading.background_type = "VIEWPORT"
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    if blend:
        bpy.ops.wm.save_as_mainfile(filepath=blend)


args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
write_header()
if "--preview" in args:
    preview(args[args.index("--preview") + 1], args[args.index("--blend") + 1] if "--blend" in args else None)
