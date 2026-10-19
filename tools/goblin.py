"""Builds Grimble's low-poly head and writes it as C++ data for the plugin's renderer.

Run headless:
    Blender -b --factory-startup -noaudio -P tools/goblin.py -- [--preview OUT.png] [--blend OUT.blend]

Writes src/GoblinMesh.h: vertices, triangles with a material, and for each vertex the part it belongs to. The plugin
moves the parts itself (ears with the pitch, nose with the nose, mouth with the output), so the parts carry pivots
and axes instead of shape keys.

Coordinates in the header: x right, y up, z towards the viewer; the head is about 2 units tall.
"""

import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HEADER = os.path.join(ROOT, "src", "GoblinMesh.h")

# materials: index, name, colour for the preview (the plugin has its own palette, by index)
MATERIALS = [
    ("skin", (0.47, 0.65, 0.27)),
    ("skin_dark", (0.30, 0.42, 0.17)),
    ("inner_ear", (0.72, 0.43, 0.36)),
    ("eye", (0.94, 0.82, 0.39)),
    ("pupil", (0.03, 0.03, 0.03)),
    ("mouth", (0.16, 0.05, 0.07)),
    ("tooth", (0.93, 0.90, 0.75)),
    ("cloak", (0.23, 0.16, 0.30)),
    ("gold", (0.91, 0.72, 0.28)),
    ("metal", (0.60, 0.64, 0.66)),
    ("light", (0.65, 0.88, 0.29)),
    ("nose_tip", (0.55, 0.66, 0.30)),
    ("tongue", (0.64, 0.21, 0.23)),
]
M = {name: i for i, (name, _) in enumerate(MATERIALS)}

# parts the plugin moves; the order is the enum in the header
PARTS = ["body", "head", "ear_left", "ear_right", "nose", "eyes", "pupils", "mouth", "jaw", "antenna", "bulb",
         "ring_left", "ring_right"]
P = {name: i for i, name in enumerate(PARTS)}

verts = []      # Vector, Blender space: x right, -y towards the viewer, z up
faces = []      # (a, b, c, material)
part_of = []    # per vertex
pivots = {}     # part -> (pivot, axis), Blender space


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


# --- the head ----------------------------------------------------------------------------------------------------

def head_shape(p):
    x, y, z = p
    z *= 1.06
    y *= 0.92
    if z > 0:
        x *= 1 + 0.3 * z                # a wide skull
    else:
        x *= 1 + 0.42 * z               # a narrow jaw
        y -= 0.22 * z * z               # the chin forward
    if z < -0.6:
        z -= 0.12 * (-z - 0.6)          # a pointed chin
    if -0.1 < z < 0.45 and y < -0.45:   # the brow ridge
        y -= 0.06
    if -0.05 < z < 0.3 and abs(x) > 0.55 and y < 0:
        y -= 0.05                       # cheekbones
    return Vector((x, y, z))


add(sphere(14, 10, 1.0), M["skin"], P["head"], shape=head_shape)

# warts and a tuft
for x, y, z, r in ((0.58, -0.62, 0.52, 0.06), (-0.52, -0.78, -0.25, 0.045), (0.2, -0.55, 0.85, 0.04)):
    add(ico(1, r), M["skin_dark"], P["head"], at(x, y, z))
for k in (-1, 0, 1):
    add(cone(4, 0.035, 0.0, 0.55), M["skin_dark"], P["head"],
        at(0.06 * k, 0.05, 1.1) @ aim((0.45 * k + 0.15, 0.1, 1.0)))

# brows: low at the nose
for s in (-1, 1):
    m = at(0.33 * s, -0.93, 0.34) @ Matrix.Rotation(math.radians(-17 * s), 4, "Y") @ scale(0.27, 0.07, 0.055)
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=2.0)
    bm.verts.index_update()
    add(bm, M["skin_dark"], P["head"], m)

# eyes: squashed, the outer corner up; slit pupils in front
for s in (-1, 1):
    centre = Vector((0.31 * s, -0.9, 0.16))
    tilt = Matrix.Rotation(math.radians(-14 * s), 4, "Y")
    add(ico(2, 1.0), M["eye"], P["eyes"], at(*centre) @ tilt @ scale(0.2, 0.1, 0.12))
    add(ico(1, 1.0), M["pupil"], P["pupils"], at(*(centre + Vector((-0.01 * s, -0.085, 0)))) @ scale(0.032, 0.03, 0.1))
pivots["eyes"] = (Vector((0, -0.9, 0.16)), Vector((0, 0, 1)))

# ears: flat pyramids out to the sides, an inner face in front
for s, part in ((-1, "ear_left"), (1, "ear_right")):
    root = Vector((0.92 * s, 0.0, 0.12))
    direction = Vector((s, 0.25, 0.42)).normalized()
    # a cone along +z, flattened across, then aimed
    m = at(*root) @ frame(direction, (0, -1, 0.15)) @ scale(1.0, 0.24, 1.0)
    add(cone(6, 0.5, 0.0, 1.25), M["skin"], P[part], m)
    inner = at(*(root + Vector((0.06 * s, -0.1, 0.01)))) @ frame(direction, (0, -1, 0.15)) @ scale(0.75, 0.1, 1.0)
    add(cone(6, 0.36, 0.0, 0.95), M["inner_ear"], P[part], inner)
    pivots[part] = (root, direction)

# the nose: a long cone forward and down, a bulb at the tip
nose_root = Vector((0, -0.93, 0.08))
nose_dir = Vector((0, -1.0, -0.38)).normalized()
add(cone(6, 0.13, 0.08, 0.62), M["skin"], P["nose"], at(*nose_root) @ aim(nose_dir))
add(ico(1, 0.15), M["nose_tip"], P["nose"], at(*(nose_root + nose_dir * 0.66)) @ scale(1.2, 1.0, 0.95))
pivots["nose"] = (nose_root, nose_dir)

# the mouth: a dark lens in front of the face; it opens down from its top edge
mouth_centre = Vector((0, -0.8, -0.56))
add(sphere(12, 6, 1.0), M["mouth"], P["mouth"], at(*mouth_centre) @ scale(0.36, 0.1, 0.085))
add(sphere(8, 4, 1.0), M["tongue"], P["mouth"], at(*(mouth_centre + Vector((0, -0.05, -0.04)))) @ scale(0.2, 0.06, 0.04))
pivots["mouth"] = (mouth_centre + Vector((0, 0, 0.075)), Vector((0, 0, -1)))
for x, h in ((-0.17, 0.09), (-0.04, 0.07), (0.12, 0.1)):     # crooked upper teeth, fixed to the head
    add(cone(4, 0.04, 0.0, h), M["tooth"], P["head"], at(x, -0.9, -0.49) @ aim((0, -0.2, -1)))
for x in (-0.19, 0.19):                                       # fangs from below, they go down with the jaw
    add(cone(4, 0.05, 0.0, 0.17), M["tooth"], P["jaw"], at(x, -0.88, -0.66) @ aim((0.1 * (1 if x < 0 else -1), -0.3, 1)))
pivots["jaw"] = pivots["mouth"]

# the cloak and its clasp
add(cone(10, 2.1, 0.75, 0.85), M["cloak"], P["body"], at(0, 0.15, -2.15))
add(cone(10, 0.8, 0.45, 0.32), M["cloak"], P["body"], at(0, 0.05, -1.32))
add(ico(1, 0.13), M["gold"], P["body"], at(0, -0.62, -1.28))

# the antenna (synth): grows from its base
antenna_base = Vector((0.22, 0.0, 1.05))
antenna_dir = Vector((0.15, 0.0, 1.0)).normalized()
add(cone(5, 0.03, 0.03, 0.85), M["metal"], P["antenna"], at(*antenna_base) @ aim(antenna_dir))
add(cone(6, 0.11, 0.11, 0.05), M["metal"], P["antenna"], at(*antenna_base) @ aim(antenna_dir))
add(ico(1, 0.11), M["light"], P["bulb"], at(*(antenna_base + antenna_dir * 0.9)))
pivots["antenna"] = (antenna_base, antenna_dir)
pivots["bulb"] = pivots["antenna"]

# earrings (ring): hang under the ears, swing about the hook
for s, part, ear in ((-1, "ring_left", "ear_left"), (1, "ring_right", "ear_right")):
    hook = pivots[ear][0] + pivots[ear][1] * 0.3 + Vector((0, -0.16, -0.22))
    add(torus(0.16, 0.03, 10, 4), M["gold"], P[part], at(*(hook + Vector((0, 0, -0.16)))))
    pivots[part] = (hook, Vector((0, 0, -1)))


# --- out ---------------------------------------------------------------------------------------------------------

def to_view(v):
    """Blender (x right, -y front, z up) to the plugin (x right, y up, z front)."""
    return (v.x, v.z, -v.y)


def write_header():
    lines = [
        "#pragma once",
        "// Generated by tools/goblin.py from Blender: do not edit, run the script.",
        "// x right, y up, z towards the viewer.",
        "",
        "namespace goblin",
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
    mesh = bpy.data.meshes.new("Grimble")
    mesh.from_pydata([tuple(v) for v in verts], [], [f[:3] for f in faces])
    for name, colour in MATERIALS:
        mat = bpy.data.materials.new(name)
        mat.diffuse_color = (*colour, 1)
        mesh.materials.append(mat)
    for poly, f in zip(mesh.polygons, faces):
        poly.material_index = f[3]
        poly.use_smooth = False
    obj = bpy.data.objects.new("Grimble", mesh)
    scene = bpy.context.scene
    scene.collection.objects.link(obj)
    cam = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
    cam.data.lens = 60
    scene.collection.objects.link(cam)
    cam.location = (2.2, -7.5, 0.6)
    cam.rotation_euler = (math.radians(88), 0, math.radians(16))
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
