"""
The car of the opening scene, seen from behind its wheel, in Blender: the grey SUV of the family's
photograph and of the news report (British, so the wheel is on the right), at night in the rain.

    python Tools/make_opening_art.py            (first: the cluster and the phone's screen)
    blender --background --factory-startup --python Tools/make_opening_car.py -- all [samples] [width]

Renders a still into Saved/OpeningPreview/car.png. The road outside is a stand-in for judging the
car by, not the scene's road.

Frame: metres, Blender's own. The ORIGIN is the driver's eye; +Y is ahead, +X his right, +Z up. The
middle of the car is at x = CAR. The ground is at GROUND.
"""
import math
import os
import random
import sys
import time

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import blender_kit as K  # noqa: E402
import make_detective_hand as Hand  # noqa: E402

GEN = os.path.join(K.ROOT, "Art", "Source", "Generated")
OUT = os.path.join(K.ROOT, "Saved", "OpeningPreview")
CAR = -0.37
GROUND = -1.38

# The wheel: its middle, how far it leans back from upright, the rim's radius and half thickness.
WHEEL = Vector((0.0, 0.50, -0.375))
LEAN = math.radians(24.0)
RIM, GRIP = 0.186, 0.0155
# Where each hand holds it, in degrees from the top, clockwise as he sees it.
HANDS = {"left": -58.0, "right": 56.0}

# The windscreen's corners: (half width, y, z) along its foot and its head.
SCREEN_FOOT = (0.735, 1.22, -0.245)
SCREEN_HEAD = (0.575, 0.36, 0.205)

# Each wiper's foot (across the glass, as screen_point's s) and how far it reaches; how far round its
# sweep they are: 180 is lying to his left along the foot of the glass, 90 is upright.
WIPERS = ((0.80, 0.78), (-0.10, 0.62))
WIPER_AT = 163.0

RNG = random.Random(330)


# ---- materials ----------------------------------------------------------------------------------

def principled(name, colour, rough=0.5, metal=0.0, coat=0.0, bump=None, spec=0.5):
    """bump: (scale, strength, distance, kind)"""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nodes, links = m.node_tree.nodes, m.node_tree.links
    b = nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*colour, 1.0)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    b.inputs["Coat Weight"].default_value = coat
    b.inputs["Specular IOR Level"].default_value = spec
    if bump:
        scale, strength, distance, kind = bump
        where = nodes.new("ShaderNodeTexCoord")
        if kind == "grain":
            tex = nodes.new("ShaderNodeTexVoronoi")
            tex.feature = "SMOOTH_F1"
            out = tex.outputs["Distance"]
        else:
            tex = nodes.new("ShaderNodeTexNoise")
            tex.inputs["Detail"].default_value = 6.0
            out = tex.outputs["Fac"] if "Fac" in tex.outputs else tex.outputs[0]
        tex.inputs["Scale"].default_value = scale
        links.new(where.outputs["Object"], tex.inputs["Vector"])
        node = nodes.new("ShaderNodeBump")
        node.inputs["Strength"].default_value = strength
        node.inputs["Distance"].default_value = distance
        links.new(out, node.inputs["Height"])
        links.new(node.outputs["Normal"], b.inputs["Normal"])
        # Hands and dust: nothing in a car that is used is evenly matt.
        wear = nodes.new("ShaderNodeTexNoise")
        wear.inputs["Scale"].default_value = 9.0
        wear.inputs["Detail"].default_value = 5.0
        links.new(where.outputs["Object"], wear.inputs["Vector"])
        ramp = nodes.new("ShaderNodeMapRange")
        ramp.inputs["From Min"].default_value, ramp.inputs["From Max"].default_value = 0.3, 0.7
        ramp.inputs["To Min"].default_value, ramp.inputs["To Max"].default_value = rough * 0.93, min(1.0, rough * 1.07)
        links.new(wear.outputs[0], ramp.inputs["Value"])
        links.new(ramp.outputs[0], b.inputs["Roughness"])
    return m


def emissive(name, colour, strength):
    m = principled(name, (0, 0, 0), 0.3)
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Emission Color"].default_value = (*colour, 1.0)
    b.inputs["Emission Strength"].default_value = strength
    return m


def screen_material(name, path, strength, rough=0.12):
    m = principled(name, (0.004, 0.004, 0.005), rough)
    nodes, links = m.node_tree.nodes, m.node_tree.links
    tex = nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(path)
    b = nodes["Principled BSDF"]
    links.new(tex.outputs["Color"], b.inputs["Emission Color"])
    b.inputs["Emission Strength"].default_value = strength
    return m


def glass(name, tint=(1, 1, 1), rough=0.0, ior=1.45):
    m = principled(name, tint, rough)
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Transmission Weight"].default_value = 1.0
    b.inputs["IOR"].default_value = ior
    return m


def pane_material():
    """The windscreen itself: clear, with a thin reflection and a bloom of grease where wipers miss."""
    m = bpy.data.materials.new("Pane")
    m.use_nodes = True
    nodes, links = m.node_tree.nodes, m.node_tree.links
    nodes.clear()
    out = nodes.new("ShaderNodeOutputMaterial")
    clear, gloss, mix = (nodes.new(n) for n in ("ShaderNodeBsdfTransparent", "ShaderNodeBsdfGlossy", "ShaderNodeMixShader"))
    clear.inputs["Color"].default_value = (0.86, 0.91, 0.89, 1)
    gloss.inputs["Roughness"].default_value = 0.02
    # Not the Fresnel node: from inside it takes the sheet for the far side of a block of glass, and at
    # a windscreen's slant that reflects everything.
    slant = nodes.new("ShaderNodeLayerWeight")
    power, scale = nodes.new("ShaderNodeMath"), nodes.new("ShaderNodeMath")
    power.operation, scale.operation = "POWER", "MULTIPLY_ADD"
    power.inputs[1].default_value = 5.0
    scale.inputs[1].default_value, scale.inputs[2].default_value = 0.6, 0.04
    links.new(slant.outputs["Facing"], power.inputs[0])
    links.new(power.outputs[0], scale.inputs[0])
    links.new(scale.outputs[0], mix.inputs[0])
    links.new(clear.outputs[0], mix.inputs[1])
    links.new(gloss.outputs[0], mix.inputs[2])
    links.new(mix.outputs[0], out.inputs["Surface"])
    return m


# ---- geometry -----------------------------------------------------------------------------------

def add(name, bm, material, smooth=40.0, bevel=0.0, segments=3, subdivide=0):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(material)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    mesh.shade_smooth()
    if subdivide:
        sub = obj.modifiers.new("sub", "SUBSURF")
        sub.levels = sub.render_levels = subdivide
    elif bevel:
        b = obj.modifiers.new("bevel", "BEVEL")
        b.width, b.segments, b.limit_method = bevel, segments, "ANGLE"
        b.harden_normals = True
    elif smooth:
        mesh.set_sharp_from_angle(angle=math.radians(smooth))
    return obj


def slab(name, centre, size, material, turn=(0, 0, 0), bevel=0.004, segments=3):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=size, verts=bm.verts)
    obj = add(name, bm, material, bevel=bevel, segments=segments)
    obj.matrix_world = Matrix.Translation(centre) @ Euler([math.radians(a) for a in turn]).to_matrix().to_4x4()
    return obj


def loft(name, sections, material, closed=False, **more):
    """Skins a row of polylines, each with the same number of points."""
    bm = bmesh.new()
    rows = [[bm.verts.new(p) for p in s] for s in sections]
    n = len(rows[0])
    for a, b in zip(rows, rows[1:]):
        for i in range(n if closed else n - 1):
            bm.faces.new((a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]))
    if closed:
        bm.faces.new(rows[0][::-1])
        bm.faces.new(rows[-1])
    return add(name, bm, material, **more)


def tube(name, path, radius, material, sides=16, flat=1.0):
    part = K.Part("x")
    K.tube(part, path, radius, sides)
    obj = add(name, part.bm, material, smooth=60)
    return obj


def ring(name, radius, thick, material, matrix, start=0.0, end=360.0, sides=20, steps=128, squash=1.0):
    """A torus, or a stretch of one, in its local XY plane; its angle from local +Y, clockwise."""
    bm = bmesh.new()
    whole = abs(end - start) >= 359.9
    count = steps if whole else max(6, int(steps * (end - start) / 360))
    rows = []
    for i in range(count + (0 if whole else 1)):
        a = math.radians(start + (end - start) * i / count)
        t = thick(math.degrees(a)) if callable(thick) else thick
        rows.append([bm.verts.new(((radius + math.cos(q) * t) * math.sin(a), (radius + math.cos(q) * t) * math.cos(a), math.sin(q) * t * squash))
                     for q in (2 * math.pi * k / sides for k in range(sides))])
    pairs = list(zip(rows, rows[1:])) + ([(rows[-1], rows[0])] if whole else [])
    for a, b in pairs:
        for k in range(sides):
            bm.faces.new((a[k], a[(k + 1) % sides], b[(k + 1) % sides], b[k]))
    if not whole:
        bm.faces.new(rows[0][::-1])
        bm.faces.new(rows[-1])
    obj = add(name, bm, material, smooth=60)
    obj.matrix_world = matrix
    return obj


def picture(name, matrix, width, height, material):
    """A flat picture in local XY, seen from local +Z."""
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("uv")
    verts = [bm.verts.new((x * width / 2, y * height / 2, 0)) for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    face = bm.faces.new(verts)
    for loop, c in zip(face.loops, ((0, 0), (1, 0), (1, 1), (0, 1))):
        loop[uv].uv = c
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(material)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.matrix_world = matrix
    return obj


def facing_eye(position, roll=0.0):
    """A frame at position whose +Z looks at the driver's eye and +Y is up."""
    z = (-Vector(position)).normalized()
    x = Vector((0, 0, 1)).cross(z).normalized()
    y = z.cross(x)
    m = Matrix((x, y, z)).transposed().to_4x4()
    m.translation = position
    return m @ Matrix.Rotation(math.radians(roll), 4, "Z")


def screen_point(s, t, off=0.0):
    """A point of the windscreen: s -1..1 across, t 0..1 from its foot to its head; off: outside it."""
    half = SCREEN_FOOT[0] + (SCREEN_HEAD[0] - SCREEN_FOOT[0]) * t
    bow = 1 - s * s
    y = SCREEN_FOOT[1] + (SCREEN_HEAD[1] - SCREEN_FOOT[1]) * t + 0.11 * bow * (1 - 0.35 * t)
    z = SCREEN_FOOT[2] + (SCREEN_HEAD[2] - SCREEN_FOOT[2]) * t + 0.02 * bow * t + 0.028 * math.sin(math.pi * t)
    p = Vector((CAR + half * s, y, z))
    n = Vector((0, SCREEN_HEAD[2] - SCREEN_FOOT[2], SCREEN_FOOT[1] - SCREEN_HEAD[1])).normalized()
    return p + n * off


# ---- the car ------------------------------------------------------------------------------------

class Mats:
    def __init__(self):
        self.pad = principled("Pad", (0.017, 0.017, 0.018), 0.62, bump=(620.0, 0.35, 0.0006, "grain"))
        self.hard = principled("Hard", (0.012, 0.012, 0.013), 0.5, bump=(900.0, 0.25, 0.0004, "grain"))
        self.leather = principled("Leather", (0.014, 0.013, 0.013), 0.42, bump=(480.0, 0.4, 0.0006, "grain"))
        self.gloss = principled("Gloss", (0.004, 0.004, 0.005), 0.1)
        self.satin = principled("Satin", (0.34, 0.35, 0.36), 0.32, metal=1.0, bump=(60.0, 0.05, 0.0004, "noise"))
        self.cloth = principled("Cloth", (0.11, 0.105, 0.10), 0.95, bump=(1400.0, 0.5, 0.0006, "noise"))
        self.rubber = principled("Rubber", (0.008, 0.008, 0.008), 0.75)
        self.thread = principled("Thread", (0.17, 0.165, 0.16), 0.85)
        self.paint = principled("Paint", (0.075, 0.08, 0.088), 0.3, metal=0.75, coat=1.0)
        self.dark = principled("Dark", (0.002, 0.002, 0.002), 0.9)
        self.white = emissive("LitWhite", (0.75, 0.86, 1.0), 0.9)
        self.amber = emissive("LitAmber", (1.0, 0.42, 0.12), 1.6)
        self.red = emissive("LitRed", (1.0, 0.06, 0.03), 1.1)
        self.mirror = principled("Mirror", (0.75, 0.77, 0.8), 0.02, metal=1.0)


def build_dash(m):
    left, right = CAR - 0.735, CAR + 0.735

    def section(x):
        """The dash's outline at x, from the windscreen's foot over the top and down to the knees."""
        s = (x - CAR) / 0.735
        back = 0.10 * (1 - s * s)
        hood = math.exp(-((x / 0.235) ** 4))                       # the cowl over the dials
        lip = 0.70 - 0.035 * hood + 0.05 * abs(s) ** 3
        top = -0.262 + 0.045 * hood - 0.012 * s * s
        return [Vector(p) for p in (
            (x, SCREEN_FOOT[1] + back + 0.02, -0.262), (x, 1.05, -0.262 + 0.010), (x, 0.90, top - 0.004 + 0.008 * (1 - hood)),
            (x, lip + 0.09, top), (x, lip + 0.03, top - 0.001), (x, lip + 0.006, top - 0.010), (x, lip, top - 0.022),
            (x, lip + 0.010, top - 0.034), (x, lip + 0.035 + 0.05 * hood, top - 0.040))]

    xs = [left + (right - left) * i / 90 for i in range(91)]
    loft("dash_top", [section(x) for x in xs], m.pad, smooth=70)
    # A seam sewn along the lip.
    for i in range(210):
        x = left + 0.02 + (right - left - 0.04) * i / 209
        a = section(x)[3].lerp(section(x)[4], 0.5)
        slab("stitch", a + Vector((0, 0, 0.0008)), (0.0042, 0.0011, 0.0011), m.thread, (0, 0, 14), bevel=0)

    def face(x, d0, z0, d1, z1):
        s = (x - CAR) / 0.735
        bend = 0.05 * abs(s) ** 3
        return [Vector((x, 0.735 + d0 + bend, z0)), Vector((x, 0.735 + d1 + bend, z1))]
    away = [x for x in xs if x < -0.215]
    near = [x for x in xs if x > 0.215]
    for side in (away, near):
        loft("dash_face", [face(x, 0.0, -0.29, -0.005, -0.375) for x in side], m.hard)
        # The strip of metal across it, and what is under the strip.
        loft("dash_strip", [[p + Vector((0, d, 0)) for p, d in zip(
            [face(x, -0.012, -0.375, -0.012, -0.375)[0], face(x, -0.016, -0.380, 0, 0)[0], face(x, -0.016, -0.394, 0, 0)[0], face(x, -0.010, -0.399, 0, 0)[0]],
            (0, 0, 0, 0))] for x in side], m.satin, smooth=30)
        loft("dash_low", [[Vector((x, 0.725, -0.399)), Vector((x, 0.700, -0.42)), Vector((x, 0.705, -0.55)), Vector((x, 0.78, -0.72))] for x in side], m.pad, smooth=70)
    loft("dash_behind_wheel", [[Vector((x, 0.76, -0.385)), Vector((x, 0.70, -0.42)), Vector((x, 0.70, -0.55)), Vector((x, 0.78, -0.72))]
                               for x in (-0.22, 0.22)], m.hard)


def build_cluster(m):
    lit = screen_material("Cluster", os.path.join(GEN, "opening_cluster.png"), 1.5)
    centre = Vector((0.0, 0.775, -0.349))
    tilt = Euler((math.radians(90 - 17), 0, 0)).to_matrix().to_4x4()
    frame = Matrix.Translation(centre) @ tilt
    picture("cluster", frame, 0.335, 0.123, lit)
    for x in (-0.0922, 0.0922):
        ring("cluster_ring", 0.0565, 0.0028, m.satin, frame @ Matrix.Translation((x, -0.0015, 0.004)), squash=1.6)
    for x in (-0.175, 0.175):
        slab("cluster_cheek", centre + Vector((x, -0.03, 0.0)), (0.016, 0.12, 0.15), m.hard)
    slab("cluster_sill", centre + Vector((0, -0.035, -0.072)), (0.36, 0.10, 0.012), m.hard)


def build_wheel(m):
    # Local: +Y up the wheel, +Z towards the driver.
    frame = Matrix.Translation(WHEEL) @ Matrix.Rotation(math.radians(90) - LEAN, 4, "X")

    def thick(a):
        a = (a + 180) % 360 - 180
        return GRIP * (1 + 0.09 * math.exp(-(((abs(a) - 72) / 20) ** 2)))
    ring("rim", RIM, thick, m.leather, frame, squash=1.08)
    # The seam round the inside of the rim, a stitch at a time.
    for i in range(150):
        a = math.radians(360 * i / 150)
        r = RIM - GRIP * 0.97
        p = frame @ Vector((r * math.sin(a), r * math.cos(a), GRIP * 0.42))
        o = slab("rim_stitch", p, (0.0046, 0.0012, 0.0012), m.thread, bevel=0)
        o.matrix_world = Matrix.Translation(p) @ frame.to_3x3().to_4x4() @ Matrix.Rotation(-a + 0.35, 4, "Z")

    def pad(points, z0, z1, material, bevel, name):
        bm = bmesh.new()
        low = [bm.verts.new((x, y, z0)) for x, y in points]
        high = [bm.verts.new((x * 0.93, y * 0.93, z1)) for x, y in points]
        bm.faces.new(low[::-1])
        bm.faces.new(high)
        for i in range(len(points)):
            j = (i + 1) % len(points)
            bm.faces.new((low[i], low[j], high[j], high[i]))
        o = add(name, bm, material, bevel=bevel, segments=5)
        o.matrix_world = frame
        return o
    boss = [(-0.070, 0.038), (-0.045, 0.054), (0.0, 0.058), (0.045, 0.054), (0.070, 0.038), (0.072, -0.012), (0.050, -0.052), (0.0, -0.064), (-0.050, -0.052), (-0.072, -0.012)]
    pad(boss[::-1], -0.045, 0.012, m.pad, 0.012, "boss")
    ring("boss_badge", 0.0135, 0.0016, m.satin, frame @ Matrix.Translation((0, 0.004, 0.0125)), sides=10, steps=48)
    for side in (-1, 1):
        # A spoke out to each side with its buttons, in a satin frame.
        spoke = [[Vector((side * x, y + dy, z)) for dy, z in ((h, -0.012), (h * 0.9, 0.0), (-h * 0.9, 0.0), (-h, -0.012), (0, -0.022))]
                 for x, y, h, in ((0.055, 0.004, 0.034), (0.09, 0.006, 0.026), (0.13, 0.008, 0.021), (RIM - 0.004, 0.012, 0.019))]
        o = loft("spoke", spoke, m.hard, closed=True, bevel=0.004)
        o.matrix_world = frame
        for k, (x, y) in enumerate(((0.093, 0.016), (0.093, -0.005), (0.122, 0.018), (0.122, -0.002))):
            b = slab("button", (0, 0, 0), (0.021, 0.0135, 0.007), m.gloss, bevel=0.002)
            b.matrix_world = frame @ Matrix.Translation((side * x, y, 0.001))
            l = slab("button_mark", (0, 0, 0), (0.0055, 0.0013, 0.0004), m.white, bevel=0)
            l.matrix_world = frame @ Matrix.Translation((side * x, y, 0.0047))
            if k % 2 == 0:
                l = slab("button_mark", (0, 0, 0), (0.0013, 0.0055, 0.0004), m.white, bevel=0)
                l.matrix_world = frame @ Matrix.Translation((side * x, y, 0.0047))
    low = [[Vector((x * w, y, z)) for x, z in ((-1, -0.012), (-0.8, 0.0), (0.8, 0.0), (1, -0.012), (0, -0.02))]
           for y, w in ((-0.045, 0.030), (-0.10, 0.020), (-RIM + 0.004, 0.024))]
    loft("spoke_low", low, m.satin, closed=True, bevel=0.003).matrix_world = frame
    # The column, and the stalks either side of it.
    axis = frame.to_3x3() @ Vector((0, 0, -1))
    tube("column", [WHEEL + axis * 0.03, WHEEL + axis * 0.10, WHEEL + axis * 0.26], [0.045, 0.055, 0.065], m.hard, 24)
    for side in (-1, 1):
        base = WHEEL + axis * 0.075
        tube("stalk", [base + Vector((side * 0.04, 0, 0.0)), base + Vector((side * 0.10, 0, 0.012)), base + Vector((side * 0.148, -0.006, 0.022))],
             [0.007, 0.0065, 0.0085], m.hard)


def build_middle(m):
    """What is between the two seats: the vents, the screen (off), the heater, the phone in its holder."""
    y = 0.735
    slab("screen_case", (CAR, y - 0.010, -0.315), (0.235, 0.05, 0.105), m.hard, (-10, 0, 0), bevel=0.008)
    slab("screen_glass", (CAR, y - 0.0365, -0.3105), (0.205, 0.003, 0.082), m.gloss, (-10, 0, 0), bevel=0.001)
    for x in (CAR - 0.165, CAR + 0.150):
        for i in range(5):
            slab("vent_slat", (x, y - 0.018, -0.287 - i * 0.0155), (0.068, 0.022, 0.0025), m.gloss, (24, 0, 0), bevel=0.0006)
        slab("vent_back", (x, y + 0.012, -0.318), (0.074, 0.006, 0.086), m.dark)
        for dz in (-0.0405, 0.0405):
            slab("vent_rim", (x, y - 0.024, -0.318 + dz), (0.082, 0.014, 0.0045), m.satin, bevel=0.0015)
        for dx in (-0.039, 0.039):
            slab("vent_rim", (x + dx, y - 0.024, -0.318), (0.0045, 0.014, 0.082), m.satin, bevel=0.0015)
        slab("vent_tab", (x, y - 0.031, -0.318), (0.009, 0.008, 0.011), m.satin, bevel=0.002)
    # The far vent, and the door's, round.
    for x, yy in ((CAR - 0.655, 0.755), (CAR + 0.650, 0.755)):
        frame = Matrix.Translation((x, yy - 0.030, -0.330)) @ Matrix.Rotation(math.radians(90), 4, "X")
        ring("round_vent", 0.037, 0.0042, m.satin, frame, steps=64)
        for i in (-2, -1, 0, 1, 2):
            slab("round_slat", (x, yy - 0.026, -0.330 + i * 0.013), (2 * math.sqrt(0.036 ** 2 - (i * 0.013) ** 2), 0.014, 0.002), m.gloss, (20, 0, 0), bevel=0)
    slab("stack", (CAR, 0.722, -0.49), (0.285, 0.05, 0.20), m.gloss, (12, 0, 0), bevel=0.01)
    for i, x in enumerate((-0.088, 0.0, 0.088)):
        frame = Matrix.Translation((CAR + x, 0.690, -0.468)) @ Matrix.Rotation(math.radians(90 + 12), 4, "X")
        part = K.Part("x")
        K.lathe(part, [(0.0, 0.0), (0.0255, 0.0), (0.0250, 0.016), (0.0225, 0.021), (0.0, 0.0215)], Matrix.Identity(4), 40)
        add("knob", part.bm, m.hard, smooth=35).matrix_world = frame
        ring("knob_ring", 0.0262, 0.0016, m.satin, frame @ Matrix.Translation((0, 0, 0.003)), sides=8, steps=48)
        ring("knob_light", 0.0305, 0.0006, m.amber, frame @ Matrix.Translation((0, 0, 0.0008)), -130, -130 + 70 + 60 * i, sides=6)
        mark = slab("knob_mark", (0, 0, 0), (0.0016, 0.011, 0.0005), m.white, bevel=0)
        mark.matrix_world = frame @ Matrix.Rotation(math.radians(130 - 60 * i), 4, "Z") @ Matrix.Translation((0, 0.012, 0.0217))
    slab("hazard", (CAR, 0.692, -0.4185), (0.036, 0.012, 0.013), m.gloss, bevel=0.002)
    ring("hazard_mark", 0.0038, 0.0005, m.red, Matrix.Translation((CAR, 0.6855, -0.4185)) @ Matrix.Rotation(math.radians(90), 4, "X"), sides=6, steps=3)
    slab("console", (CAR, 0.40, -0.70), (0.25, 0.75, 0.12), m.hard, bevel=0.02)

    # The phone, clipped to the vent by the wheel, the call on its screen.
    p = Vector((-0.262, 0.655, -0.247))
    frame = facing_eye(p) @ Matrix.Rotation(math.radians(-10), 4, "X")
    body = slab("phone", (0, 0, 0), (0.0725, 0.150, 0.008), m.gloss, bevel=0.0035)
    body.matrix_world = frame
    lit = screen_material("Phone", os.path.join(GEN, "opening_phone.png"), 1.6, 0.05)
    picture("phone_screen", frame @ Matrix.Translation((0, 0, 0.0043)), 0.067, 0.1407, lit)
    for side in (-1, 1):
        j = slab("phone_jaw", (0, 0, 0), (0.007, 0.034, 0.016), m.rubber, bevel=0.002)
        j.matrix_world = frame @ Matrix.Translation((side * 0.0395, -0.02, 0.0))
    tube("phone_arm", [frame @ Vector((0, -0.02, -0.006)), frame @ Vector((0.0, -0.028, -0.035)), Vector((CAR + 0.150, 0.715, -0.318))], 0.0075, m.rubber)


def build_frame(m):
    """Everything round the glass: the pillars, the roof's edge, the visors, the mirrors, his door."""
    for side in (-1, 1):
        rows = []
        for i in range(13):
            t = -0.06 + 1.12 * i / 12
            p = screen_point(side, t)
            inward, back = Vector((-side, 0, 0)), Vector((0, -1, 0))
            w, d = 0.050 + 0.02 * (1 - t), 0.085
            rows.append([p + inward * w + back * 0.004, p + inward * w * 0.85 + back * 0.028, p + inward * 0.012 + back * d,
                         p - inward * 0.035 + back * d, p - inward * 0.05, p - inward * 0.02 - back * 0.02])
        loft("pillar", rows, m.cloth, closed=True, subdivide=2)
    # The roof lining, from the head of the glass back over him.
    rows = []
    for i in range(25):
        s = -1 + 2 * i / 24
        h = screen_point(s, 1.0)
        rows.append([h + Vector((0, 0.03, 0.012)), h + Vector((0, 0.006, -0.012)), h + Vector((0, -0.02, -0.016)), h + Vector((0, -0.08, -0.004)),
                     h + Vector((0, -0.45, 0.02)), h + Vector((0, -1.3, 0.02))])
    loft("roof", rows, m.cloth, smooth=70)
    for x in (0.02, CAR * 2 - 0.02):
        v = slab("visor", (x, 0.275, 0.183), (0.36, 0.165, 0.016), m.cloth, (9, 0, 0), bevel=0.007, segments=4)
        tube("visor_rod", [Vector((x - 0.16, 0.352, 0.186)), Vector((x + 0.16, 0.352, 0.186))], 0.004, m.hard, 10)
    # The dotted black band baked into the edge of the glass.
    for t0, t1 in ((-0.02, 0.055), (0.955, 1.03)):
        loft("band", [[screen_point(-1 + 2 * i / 40, t, 0.001) for t in (t0, t1)] for i in range(41)], m.rubber)

    # The mirror on the glass, its housing, a dark back seat in it.
    p = Vector((CAR + 0.01, 0.475, 0.105))
    frame = facing_eye(p) @ Matrix.Rotation(math.radians(14), 4, "Y")
    outline = []
    for k in range(48):
        a = 2 * math.pi * k / 48
        c, s = math.cos(a), math.sin(a)
        outline.append((0.122 * math.copysign(abs(c) ** 0.42, c), 0.034 * math.copysign(abs(s) ** 0.62, s)))

    def shell(name, layers, material):
        o = loft(name, [[Vector((x * f, y * f, z)) for x, y in outline] for f, z in layers], material, closed=True, smooth=50)
        o.matrix_world = frame
    shell("mirror_case", ((0.55, -0.042), (0.85, -0.032), (0.99, -0.014), (1.0, 0.0), (0.985, 0.004)), m.hard)
    shell("mirror_glass", ((0.94, 0.0038), (0.935, 0.0050)), m.mirror)
    tube("mirror_stem", [frame @ Vector((0, 0.005, -0.03)), frame @ Vector((0, 0.045, -0.06)), screen_point(0.01, 0.90)], [0.010, 0.009, 0.016], m.hard)

    # His door: the top of it, its handle's hollow left out, the seal, the frame of its window.
    door = CAR + 0.735
    rows = []
    for i in range(20):
        y = 0.80 - 1.5 * i / 19
        rows.append([Vector((door + 0.05, y, -0.225)), Vector((door - 0.005, y, -0.222)), Vector((door - 0.028, y, -0.235)), Vector((door - 0.030, y, -0.27)),
                     Vector((door - 0.012, y, -0.40)), Vector((door - 0.06, y, -0.45)), Vector((door - 0.05, y, -0.75))])
    loft("door", rows, m.pad, smooth=70)
    far = CAR - 0.735
    loft("door_far", [[Vector((2 * CAR - p.x, p.y, p.z)) for p in r] for r in rows], m.pad, smooth=70)
    # The outside mirror on his side.
    q = Vector((door + 0.135, 0.735, -0.165))
    case = slab("wing_case", q + Vector((0, 0.035, 0)), (0.205, 0.075, 0.135), m.paint, (0, 0, -16), bevel=0.03, segments=6)
    slab("wing_glass", q + Vector((-0.012, -0.006, 0)), (0.175, 0.004, 0.110), m.mirror, (0, 0, -16), bevel=0.0015)


def build_behind(m):
    """What the mirror sees: a dark car with the rear window in it."""
    for centre, size in (((CAR, -2.3, -0.75), (1.9, 0.05, 1.1)), ((CAR, -2.3, 0.35), (1.9, 0.05, 0.4)), ((CAR - 0.85, -2.3, 0), (0.6, 0.05, 1.2)), ((CAR + 0.85, -2.3, 0), (0.6, 0.05, 1.2))):
        slab("behind", centre, size, m.dark, bevel=0)
    for x in (0.0, 2 * CAR):
        slab("headrest", (x, -0.95, -0.02), (0.27, 0.11, 0.19), m.leather, bevel=0.05, segments=6)


def build_outside_of_car(m):
    """The bonnet, and the wipers at the start of their sweep back up."""
    rows = []
    for i in range(15):
        t = i / 14
        y = 1.36 + 1.02 * t
        z = -0.300 - 0.055 * t - 0.12 * t ** 4
        half = 0.80 - 0.05 * t * t
        row = []
        for k in range(41):
            s = -1 + 2 * k / 40
            crease = 0.014 * math.exp(-(((abs(s) - 0.62) / 0.06) ** 2))
            row.append(Vector((CAR + half * s, y + 0.10 * (1 - s * s) * t - 0.02 * (1 - s * s), z - 0.05 * abs(s) ** 3.2 + crease * (1 - 0.4 * t))))
        rows.append(row)
    loft("bonnet", rows, m.paint, smooth=0)
    slab("cowl", (CAR, 1.34, -0.300), (1.5, 0.14, 0.02), m.rubber)

    build_wipers(m.rubber)


def build_wipers(rubber):
    for foot, reach in WIPERS:
        # Up the glass from its foot, in centimetres of glass: s and t both by its own size.
        a = math.radians(WIPER_AT)

        def at(r, off):
            return screen_point(foot + math.cos(a) * r / 0.65, 0.01 + math.sin(a) * r / 0.95, off)
        tube("wiper_foot", [at(0.0, 0.0), at(0.0, 0.03)], 0.014, rubber)
        tube("wiper_arm", [at(0.0, 0.022), at(reach * 0.3, 0.034), at(reach * 0.62, 0.022)], [0.009, 0.007, 0.005], rubber, 10)
        tube("wiper_blade", [at(reach * (0.24 + 0.76 * k / 12), 0.007 + 0.006 * math.sin(math.pi * k / 12)) for k in range(13)], 0.0055, rubber, 8)


# ---- glass and water ----------------------------------------------------------------------------

def swept(s, t):
    """Whether the wipers have just cleared this part of the glass: two fans about their feet."""
    p = Vector((s * 0.65, t * 0.95))
    for foot, reach in WIPERS:
        d = p - Vector((foot * 0.65, 0.0095))
        if reach * 0.24 < d.length < reach and 84 < math.degrees(math.atan2(d.y, d.x)) < 178:
            return True
    return False


def build_glass(m):
    pane = loft("windscreen", [[screen_point(-1 + 2 * i / 48, j / 24) for j in range(25)] for i in range(49)], pane_material(), smooth=0)
    pane.visible_shadow = False
    side = CAR + 0.755
    bm = bmesh.new()
    bm.faces.new([bm.verts.new(p) for p in ((side, 0.98, -0.23), (side, -0.6, -0.23), (side - 0.10, -0.6, 0.18), (side - 0.10, 0.30, 0.19))])
    add("side_glass", bm, bpy.data.materials["Pane"], smooth=0).visible_shadow = False

    # Drops: thick where the blades do not reach, and what has fallen since they passed.
    water = glass("Water", ior=1.33)
    # One ball, copied by hand into one mesh: a bmesh operator walks the whole mesh for every drop.
    ball = bmesh.new()
    bmesh.ops.create_icosphere(ball, subdivisions=2, radius=1.0)
    ball_points = [v.co.copy() for v in ball.verts]
    ball_faces = [[v.index for v in f.verts] for f in ball.faces]
    ball.free()
    points, faces = [], []
    normal = Vector((0, SCREEN_HEAD[2] - SCREEN_FOOT[2], SCREEN_FOOT[1] - SCREEN_HEAD[1])).normalized()
    up = (screen_point(0, 0.6) - screen_point(0, 0.5)).normalized()
    side_way = up.cross(normal)
    basis = Matrix((side_way, up, normal)).transposed().to_4x4()

    def drop(p, w, h, d, frame):
        lean, start = RNG.uniform(-0.15, 0.15), len(points)
        turn = Matrix.Translation(p) @ frame
        for c in ball_points:
            x, z = c.x + lean * c.y + 0.10 * math.sin(3 * c.y + w * 9000), max(c.z, -0.12)
            points.append(turn @ Vector((x * w * (1 - 0.22 * c.y), c.y * h, z * d)))
        faces.extend([[start + k for k in f] for f in ball_faces])
    count = 0
    while count < 5200:
        s, t = RNG.uniform(-0.98, 0.98), RNG.uniform(0.05, 0.96)
        clean = swept(s, t)
        if clean and RNG.random() < 0.70:
            continue
        r = 0.0007 + 0.0024 * RNG.random() ** 3.2
        if clean:
            r *= 0.62
        drop(screen_point(s, t, 0.0005), r, r * RNG.uniform(1.0, 1.45), r * 0.55, basis)
        count += 1
    # Runs coming down the dry edges, each a beaded line with its head at the foot.
    for _ in range(46):
        s, t = RNG.uniform(-0.97, 0.97), RNG.uniform(0.35, 0.95)
        if swept(s, t):
            continue
        for k in range(RNG.randint(8, 34)):
            t -= 0.010
            s += RNG.uniform(-0.003, 0.003)
            if t < 0.05 or swept(s, t):
                break
            r = RNG.uniform(0.0010, 0.0017)
            drop(screen_point(s, t, 0.0004), r, 0.0058, r * 0.5, basis)
        drop(screen_point(s, max(t, 0.05), 0.0005), 0.0026, 0.0036, 0.0016, basis)
    # And his own window, which nothing wipes.
    out = Vector((1, 0, 0.24)).normalized()
    along = Vector((0, -1, 0))
    turned = Matrix((along, out.cross(along), out)).transposed().to_4x4()
    for _ in range(1500):
        t = RNG.random()
        r = 0.0008 + 0.0028 * RNG.random() ** 3
        drop(Vector((side - 0.10 * t + 0.0006, RNG.uniform(-0.1, 0.9 - 0.62 * t), -0.23 + 0.41 * t)), r, r * 1.3, r * 0.5, turned)
    mesh = bpy.data.meshes.new("drops")
    mesh.from_pydata(points, [], faces)
    mesh.shade_smooth()
    mesh.materials.append(water)
    obj = bpy.data.objects.new("drops", mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.visible_shadow = False


# ---- the hands ----------------------------------------------------------------------------------

def build_hands():
    """
    MakeHuman's hand from the lantern (Tools/make_detective_hand.py), opened round a wheel's rim. It
    has to be built before anything else: building it clears the scene.
    """
    Hand.CURL.update({"index": (40.0, 62.0, 34.0), "middle": (48.0, 66.0, 36.0), "ring": (52.0, 68.0, 36.0), "pinky": (54.0, 66.0, 34.0)})
    Hand.THUMB = (("thumb_01", (4.0, 0.0, -10.0)), ("thumb_02", (14.0, 0.0, 0.0)), ("thumb_03", (18.0, 0.0, 0.0)))
    Hand.WRIST = (-14.0, 0.0, 0.0)
    pieces, marks = Hand.build()
    inverse = Hand.hand_frame(marks).inverted()
    for obj in pieces:
        Hand.keep_arm(obj, marks)
        obj.data.transform(inverse)
    forearm = (inverse.to_3x3() @ (marks["elbow"] - marks["wrist"])).normalized()
    wrist = inverse @ marks["wrist"]
    pieces.append(shirt_cuff([o for o in pieces if o.name.startswith("Suit")][0], wrist, -forearm))
    for obj in pieces:
        for poly in obj.data.polygons:
            poly.use_smooth = True
    return pieces, forearm


def shirt_cuff(sleeve, wrist, way):
    """A finger's width of white shirt out of the end of the sleeve; way: from the elbow to the hand."""
    bm = bmesh.new()
    bm.from_mesh(sleeve.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0002)
    edges = {e for e in bm.edges if e.is_boundary}
    loops = []
    while edges:
        first = edges.pop()
        loop = [first.verts[0], first.verts[1]]
        while True:
            step = next((e for e in loop[-1].link_edges if e in edges), None)
            if step is None:
                break
            edges.discard(step)
            loop.append(step.other_vert(loop[-1]))
        if loop[0] is loop[-1]:
            loop.pop()
        loops.append([v.co.copy() for v in loop])
    bm.free()
    loops = [l for l in loops if len(l) > 7]
    print("OPENING sleeve openings:", [(len(l), round((sum(l, Vector()) / len(l) - wrist).length, 3)) for l in loops])
    end = min(loops, key=lambda l: (sum(l, Vector()) / len(l) - wrist).length)
    middle = sum(end, Vector()) / len(end)
    rows = [[middle + (p - middle) * f + way * d for p in end] for f, d in ((0.92, -0.030), (0.96, 0.010), (0.95, 0.0255), (0.92, 0.0275), (0.88, 0.024), (0.86, -0.02))]
    white = principled("Shirt", (0.52, 0.52, 0.50), 0.85, bump=(1500.0, 0.25, 0.0004, "noise"))
    return loft("Shirt_baked", [r + r[:1] for r in rows], white, smooth=0)


def wheel_frame(turned=0.0):
    """The wheel's own frame (+Y up it, +Z to the driver), turned so many degrees to the right."""
    return Matrix.Translation(WHEEL) @ Matrix.Rotation(math.radians(90) - LEAN, 4, "X") @ Matrix.Rotation(math.radians(-turned), 4, "Z")


def hand_matrix(which, forearm, turned=0.0):
    """A hand shut on the rim where it holds it, the arm behind it going to an elbow that stays put:
    the wheel takes the hand round, and the forearm swings after it."""
    a = math.radians(HANDS[which])
    side = -1 if which == "left" else 1
    frame = wheel_frame(turned)
    grip = frame @ Vector((RIM * math.sin(a), RIM * math.cos(a), 0.0))
    # Down the rim, from the index finger to the little one.
    x = (frame.to_3x3() @ Vector((math.cos(a) * side, -math.sin(a) * side, 0.0))).normalized()
    mirror = Matrix.Identity(4) if which == "left" else Matrix.Diagonal((1, -1, 1, 1))
    local = (mirror.to_3x3() @ forearm).normalized()
    elbow = (Vector((side * 0.30, 0.13, -0.60)) - grip).normalized()
    # A frame that does not jump as the wheel turns, then about the rim until the arm lies to the elbow.
    z = (Vector((0, 0, 1)) - x * x.z).normalized()
    r = Matrix((x, z.cross(x), z)).transposed()
    v = r @ local
    v, e = v - x * v.dot(x), elbow - x * elbow.dot(x)
    r = Matrix.Rotation(math.atan2(x.dot(v.cross(e)), v.dot(e)), 3, x) @ r
    return Matrix.Translation(grip) @ r.to_4x4() @ mirror


def place_hands(pieces, forearm):
    for which in HANDS:
        put = hand_matrix(which, forearm)
        for obj in pieces:
            copy = bpy.data.objects.new("{}_{}".format(which, obj.name), obj.data)
            bpy.context.scene.collection.objects.link(copy)
            copy.matrix_world = put
            copy["forearm"] = list(forearm)
            sub = copy.modifiers.new("sub", "SUBSURF")
            sub.levels = sub.render_levels = 2
            if obj.name.startswith("Suit"):
                # What a sleeve does over a bent elbow.
                folds = bpy.data.textures.get("folds") or bpy.data.textures.new("folds", "CLOUDS")
                folds.noise_scale, folds.noise_depth = 0.045, 2
                crease = copy.modifiers.new("folds", "DISPLACE")
                crease.texture, crease.strength, crease.mid_level = folds, 0.016, 0.5
    for obj in pieces:
        bpy.data.objects.remove(obj)


# ---- a road to look at --------------------------------------------------------------------------

def bend(y):
    """The middle of the road, across, at y: long easy bends, and he keeps to the left of it."""
    return CAR + 1.65 + 3.0 * (math.sin(2 * math.pi * y / 170.0 - 0.55) + math.sin(0.55))


def build_road(length=125.0):
    """The road through the wood. Returns the trees, for whoever moves the car along it."""
    m = principled("Asphalt", (0.05, 0.05, 0.052), 0.45, bump=(260.0, 0.6, 0.004, "noise"))
    nodes, links = m.node_tree.nodes, m.node_tree.links
    wet = nodes.new("ShaderNodeTexNoise")
    wet.inputs["Scale"].default_value = 0.55
    wet.inputs["Detail"].default_value = 7.0
    ramp = nodes.new("ShaderNodeMapRange")
    ramp.inputs["From Min"].default_value, ramp.inputs["From Max"].default_value = 0.42, 0.60
    ramp.inputs["To Min"].default_value, ramp.inputs["To Max"].default_value = 0.40, 0.07
    where = nodes.new("ShaderNodeTexCoord")
    links.new(where.outputs["Object"], wet.inputs["Vector"])
    links.new(wet.outputs[0], ramp.inputs["Value"])
    links.new(ramp.outputs[0], nodes["Principled BSDF"].inputs["Roughness"])
    verge = ground_material()
    line = principled("Line", (0.42, 0.42, 0.38), 0.45, bump=(80.0, 0.5, 0.003, "noise"))

    middle = bend
    ys = [-8.0 + 1.6 * i for i in range(int((length + 8) / 1.6))]
    loft("road", [[Vector((middle(y) + s, y, GROUND + 0.015 * (1 - (s / 3.3) ** 2))) for s in (-3.3, -1.6, 0, 1.6, 3.3)] for y in ys], m, smooth=0)
    for way in (-1, 1):
        loft("verge", [[Vector((middle(y) + way * s, y, GROUND + h)) for s, h in VERGE] for y in ys], verge, smooth=0)
        loft("edge", [[Vector((middle(y) + way * s, y, GROUND + 0.008)) for s in (3.02, 3.12)] for y in ys], line, smooth=0)
    for i in range(int(length / 6)):
        y0 = -2.0 + i * 6.0
        loft("dash", [[Vector((middle(y) + s, y, GROUND + 0.019)) for s in (-0.05, 0.05)] for y in (y0, y0 + 1.0, y0 + 2.0)], line, smooth=0)

    return plant(length)


VERGE = ((3.25, -0.02), (3.6, 0.03), (5.0, 0.20), (9.0, 0.45), (40.0, 0.9))
WOOD = os.path.join(K.ROOT, "Art", "Source", "OpeningTrees")


def verge_height(s):
    """How high the ground stands s metres from the middle of the road."""
    for (a, ha), (b, hb) in zip(VERGE, VERGE[1:]):
        if s <= b:
            return ha + (hb - ha) * max(0.0, s - a) / (b - a)
    return VERGE[-1][1]


def ground_material():
    """Needles, moss and dead leaves: the lawn's own photograph, laid by the metre."""
    m = principled("ForestFloor", (0.02, 0.02, 0.015), 0.8)
    nodes, links = m.node_tree.nodes, m.node_tree.links
    b = nodes["Principled BSDF"]
    where, size = nodes.new("ShaderNodeTexCoord"), nodes.new("ShaderNodeMapping")
    size.inputs["Scale"].default_value = (0.5, 0.5, 0.5)
    links.new(where.outputs["Object"], size.inputs["Vector"])
    for kind, plain in (("Diffuse", False), ("nor_dx", True)):
        tex = nodes.new("ShaderNodeTexImage")
        tex.image = bpy.data.images.load(os.path.join(K.ROOT, "Art", "Source", "Textures", "forrest_ground_01_{}.jpg".format(kind)))
        links.new(size.outputs[0], tex.inputs["Vector"])
        if plain:
            tex.image.colorspace_settings.name = "Non-Color"
            normal = nodes.new("ShaderNodeNormalMap")
            if hasattr(normal, "convention"):
                normal.convention = "DIRECTX"
            links.new(tex.outputs["Color"], normal.inputs["Color"])
            links.new(normal.outputs[0], b.inputs["Normal"])
        else:
            dark = nodes.new("ShaderNodeHueSaturation")
            dark.inputs["Value"].default_value, dark.inputs["Saturation"].default_value = 0.55, 0.8
            links.new(tex.outputs["Color"], dark.inputs["Color"])
            links.new(dark.outputs["Color"], b.inputs["Base Color"])
    return m


def fetch_wood():
    """The scanned plants (Tools/fetch_opening_trees.py): {name: mesh}, everything standing on z = 0."""
    wanted = {
        "fir_tree_01": ["fir_tree_01_{}_LOD{}".format(k, n) for k in "abc" for n in (1, 2)],
        "fir_sapling_medium": ["fir_sapling_medium_{}_LOD{}".format(k, n) for k in "abc" for n in (1, 2)],
        "fern_02": ["fern_02_" + k for k in "abcd"],
        "shrub_02": ["shrub_02_{}_LOD2".format(k) for k in "abcd"],
        "grass_medium_01": ["grass_medium_01_{}_LOD2".format(k) for k in ("mid_a", "mid_b", "mid_c", "large_b", "tall_a", "tall_b", "tall_c")],
    }
    meshes = {}
    for name, objects in wanted.items():
        with bpy.data.libraries.load(os.path.join(WOOD, name, name + ".blend"), link=False) as (_, into):
            into.objects = list(objects)
        for asked, o in zip(objects, into.objects):
            turn = o.matrix_basis.copy()
            turn.translation = (0, 0, 0)
            o.data.transform(turn)
            meshes[asked] = o.data
            o.data.use_fake_user = True
            bpy.data.objects.remove(o)
    # Photographed by day, in summer: pulled back to a wet night in autumn.
    for name, saturation, value in (("fir_tree_01_twig", 0.7, 0.9), ("fir_sapling_medium_twigs", 0.65, 0.8), ("fern_02", 0.55, 0.5),
                                    ("shrub_02", 0.5, 0.45), ("grass_medium_01", 0.36, 0.32)):
        tree = bpy.data.materials[name].node_tree
        for node in [n for n in tree.nodes if n.type == "BSDF_PRINCIPLED"]:
            for link in list(node.inputs["Base Color"].links):
                dull = tree.nodes.new("ShaderNodeHueSaturation")
                dull.inputs["Saturation"].default_value, dull.inputs["Value"].default_value = saturation, value
                tree.links.new(link.from_socket, dull.inputs["Color"])
                tree.links.new(dull.outputs["Color"], node.inputs["Base Color"])
    return meshes


def undergrowth(meshes, index):
    """Four metres of the edge of the wood, from the road's side outwards along +X, in one mesh."""
    rng = random.Random(500 + index)
    bm = bmesh.new()
    materials = []

    def lay(name, x, y, size):
        mesh = meshes[name]
        material = mesh.materials[0]
        if material not in materials:
            materials.append(material)
        before = len(bm.faces)
        first = len(bm.verts)
        bm.from_mesh(mesh)
        bm.verts.ensure_lookup_table()
        bm.faces.ensure_lookup_table()
        m = Matrix.Translation((x - 3.3, y, verge_height(x) - 0.01)) @ Matrix.Rotation(rng.uniform(0, 6.28), 4, "Z") @ Matrix.Scale(size, 4)
        for v in bm.verts[first:]:
            v.co = m @ v.co
        for f in bm.faces[before:]:
            f.material_index = materials.index(material)
    grass = [n for n in meshes if n.startswith("grass")]
    ferns, shrubs = [n for n in meshes if n.startswith("fern")], [n for n in meshes if n.startswith("shrub")]
    for _ in range(95):
        lay(rng.choice(grass), 3.35 + 3.2 * rng.random() ** 1.5, rng.uniform(-2, 2), rng.uniform(1.1, 2.3))
    for _ in range(9):
        lay(rng.choice(ferns), 3.9 + 5.0 * rng.random(), rng.uniform(-2, 2), rng.uniform(0.8, 1.5))
    for _ in range(rng.randint(1, 3)):
        lay(rng.choice(shrubs), 4.4 + 4.0 * rng.random(), rng.uniform(-2, 2), rng.uniform(0.7, 1.2))
    mesh = bpy.data.meshes.new("undergrowth_{}".format(index))
    bm.to_mesh(mesh)
    bm.free()
    for material in materials:
        mesh.materials.append(material)
    return mesh


def plant(length):
    """The wood either side of the road. A tree keeps the names of its near and its far mesh."""
    meshes = fetch_wood()
    trees = []

    def stand(name, mesh, y, off, size, turn, sink=0.0, far=None, lean=0.0):
        o = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(o)
        o.matrix_world = (Matrix.Translation((bend(y) + off, y, GROUND + verge_height(abs(off)) - sink)) @ Matrix.Rotation(turn, 4, "Z")
                          @ Matrix.Rotation(lean, 4, "X") @ Matrix.Scale(size, 4))
        if far is not None:
            o["near"], o["far"] = mesh.name, far.name
        trees.append(o)
    taken = []

    def free(y, off, room):
        if any(abs(y - a) < room and abs(off - b) < room for a, b in taken[-60:]):
            return False
        taken.append((y, off))
        return True
    y = -4.0
    while y < length:
        for way in (-1, 1):
            # The first row stands close to the road, and it gets thicker behind.
            for _ in range(2):
                off = way * (5.4 + 20.0 * RNG.random() ** 1.5)
                k, at, size, turn = RNG.choice("aabbc"), y + RNG.uniform(-2, 2), RNG.uniform(0.85, 1.25), RNG.uniform(0, 6.28)
                if free(at, off, 1.7):
                    stand("tree", meshes["fir_tree_01_{}_LOD1".format(k)], at, off, size, turn, 0.12, meshes["fir_tree_01_{}_LOD2".format(k)], RNG.uniform(-0.03, 0.03))
            for _ in range(2):
                off = way * (5.2 + 11.0 * RNG.random() ** 1.3)
                k, at, size, turn = RNG.choice("abc"), y + RNG.uniform(-2, 2), RNG.uniform(0.35, 1.05), RNG.uniform(0, 6.28)
                if free(at, off, 1.2):
                    stand("tree", meshes["fir_sapling_medium_{}_LOD1".format(k)], at, off, size, turn, 0.05, meshes["fir_sapling_medium_{}_LOD2".format(k)])
        y += 3.6
    patches = [undergrowth(meshes, i) for i in range(6)]
    y = -2.0
    while y < length:
        for way in (-1, 1):
            o = bpy.data.objects.new("undergrowth", RNG.choice(patches))
            bpy.context.scene.collection.objects.link(o)
            o.matrix_world = Matrix.Translation((bend(y) + way * 3.3, y, GROUND)) @ Matrix.Rotation(0.0 if way > 0 else math.pi, 4, "Z")
        y += 3.8
    return trees


def rain_mesh(rng, name="rain"):

    # Rain in the lights. At fifty miles an hour it does not fall, it comes at the glass: what the eye
    # gets is each drop's way over one exposure, seen from the moving car.
    rain = bpy.data.materials.get("Rain") or bpy.data.materials.new("Rain")
    rain.use_nodes = True
    b = rain.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (0.9, 0.93, 1.0, 1)
    b.inputs["Roughness"].default_value = 0.4
    b.inputs["Alpha"].default_value = 0.16
    bm = bmesh.new()
    for _ in range(9000):
        y = 3.2 + 30.0 * rng.random() ** 1.1
        top = Vector((CAR + rng.uniform(-1, 1) * (1.6 + y * 0.8), y, GROUND + rng.random() * 6.0))
        way = Vector((0.05, -0.93, -0.36)) * rng.uniform(0.25, 0.42)
        w = way.cross(top).normalized() * (0.0009 + 0.00007 * y)
        bm.faces.new([bm.verts.new(p) for p in (top - w, top + w, top + way + w, top + way - w)])
    obj = add(name, bm, rain, smooth=0)
    obj.visible_shadow = False
    return obj


def build_haze():
    middle = bend
    # The haze the lamps make of it: faint sheets of light one behind another.
    for i in range(9):
        y = 7.0 + i * i * 0.9 + i * 2.0
        haze = bpy.data.materials.new("Haze")
        haze.use_nodes = True
        nodes, links = haze.node_tree.nodes, haze.node_tree.links
        nodes.clear()
        where, middle_of, ball = nodes.new("ShaderNodeTexCoord"), nodes.new("ShaderNodeMapping"), nodes.new("ShaderNodeTexGradient")
        ball.gradient_type = "QUADRATIC_SPHERE"
        glow, clear, both, out = (nodes.new(n) for n in ("ShaderNodeEmission", "ShaderNodeBsdfTransparent", "ShaderNodeAddShader", "ShaderNodeOutputMaterial"))
        gain = nodes.new("ShaderNodeMath")
        gain.operation = "MULTIPLY"
        gain.inputs[1].default_value = 0.028
        glow.inputs["Color"].default_value = (0.86, 0.92, 1.0, 1)
        links.new(where.outputs["Object"], ball.inputs["Vector"])
        links.new(ball.outputs["Fac"] if "Fac" in ball.outputs else ball.outputs[1], gain.inputs[0])
        links.new(gain.outputs[0], glow.inputs["Strength"])
        links.new(glow.outputs[0], both.inputs[0])
        links.new(clear.outputs[0], both.inputs[1])
        links.new(both.outputs[0], out.inputs["Surface"])
        nodes.remove(middle_of)
        bm = bmesh.new()
        bm.faces.new([bm.verts.new(c) for c in ((-1, 0, -1), (1, 0, -1), (1, 0, 1), (-1, 0, 1))])
        sheet = add("haze", bm, haze, smooth=0)
        sheet.matrix_world = Matrix.Translation((middle(y) - 1.0, y, GROUND + 0.9)) @ Matrix.Diagonal((4.0 + y * 0.45, 1, 1.6 + y * 0.10, 1))
        sheet.visible_shadow = sheet.visible_diffuse = False


def light(name, kind, energy, colour, matrix, **more):
    data = bpy.data.lights.new(name, kind)
    data.energy, data.color = energy, colour
    for k, v in more.items():
        setattr(data, k, v)
    obj = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(obj)
    obj.matrix_world = matrix
    return obj


def build_lights():
    # A spot shines down its local -Z: 90 about X turns that ahead, less a few degrees for the dip.
    for x in (CAR - 0.62, CAR + 0.62):
        place = Matrix.Translation((x, 2.62, GROUND + 0.78))
        light("beam", "SPOT", 8500.0, (1.0, 0.93, 0.82), place @ Matrix.Rotation(math.radians(86.5), 4, "X"), spot_size=math.radians(62), spot_blend=0.9, shadow_soft_size=0.05)
        light("far_beam", "SPOT", 9000.0, (1.0, 0.93, 0.82), place @ Matrix.Rotation(math.radians(89.0), 4, "X"), spot_size=math.radians(26), spot_blend=1.0, shadow_soft_size=0.05)
    # What comes back off the rain and the road into the car.
    back = light("back", "AREA", 16.0, (0.80, 0.90, 1.0), Matrix.Translation((CAR, 3.0, 0.5)) @ Matrix.Rotation(math.radians(-68), 4, "X"), shape="RECTANGLE", size=3.4, size_y=1.2)
    # Not to be seen itself: every drop on the glass held a picture of it, and they came out as snow.
    back.visible_transmission = back.visible_camera = False
    # The dials' and the phone's own light, helped a little on to his hands.
    light("dials", "AREA", 0.35, (0.72, 0.84, 1.0), Matrix.Translation((0, 0.73, -0.30)) @ Matrix.Rotation(math.radians(-75), 4, "X"), shape="RECTANGLE", size=0.30, size_y=0.08)
    world = bpy.data.worlds.new("night")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.055, 0.075, 0.115, 1)
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.10
    bpy.context.scene.world = world


def make_camera(name="eye"):
    """His eye: ahead, a little down, a little towards the middle of the road."""
    data = bpy.data.cameras.new(name)
    data.angle = math.radians(80)
    data.clip_start = 0.02
    data.dof.use_dof = True
    data.dof.focus_distance = 1.6
    data.dof.aperture_fstop = 13.0
    cam = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(cam)
    cam.matrix_world = Matrix.Rotation(math.radians(4.0), 4, "Z") @ Matrix.Rotation(math.radians(90 - 11.0), 4, "X")
    bpy.context.scene.camera = cam
    return cam


def film_water(m):
    """
    Drops for EEVEE, whose refraction through anything this small comes out black. A drop is a lens
    that shows the world upside down: the lit road in its top, the dark in its foot, a glint at its rim.
    """
    nodes, links = m.node_tree.nodes, m.node_tree.links
    nodes.clear()
    clear, glow, both, gloss, mix, out = (nodes.new("ShaderNode" + n) for n in ("BsdfTransparent", "Emission", "AddShader", "BsdfGlossy", "MixShader", "OutputMaterial"))
    rim, where, apart, ramp = (nodes.new("ShaderNode" + n) for n in ("LayerWeight", "NewGeometry", "SeparateXYZ", "MapRange"))
    clear.inputs["Color"].default_value = (0.72, 0.76, 0.80, 1)
    glow.inputs["Color"].default_value = (0.80, 0.90, 1.0, 1)
    gloss.inputs["Roughness"].default_value = 0.08
    rim.inputs["Blend"].default_value = 0.06
    ramp.inputs["From Min"].default_value, ramp.inputs["From Max"].default_value = -0.95, 0.5
    ramp.inputs["To Min"].default_value, ramp.inputs["To Max"].default_value = 0.01, 0.20
    links.new(where.outputs["Normal"], apart.inputs[0])
    links.new(apart.outputs["Z"], ramp.inputs["Value"])
    links.new(ramp.outputs[0], glow.inputs["Strength"])
    links.new(clear.outputs[0], both.inputs[0])
    links.new(glow.outputs[0], both.inputs[1])
    links.new(rim.outputs["Fresnel"], mix.inputs[0])
    links.new(both.outputs[0], mix.inputs[1])
    links.new(gloss.outputs[0], mix.inputs[2])
    links.new(mix.outputs[0], out.inputs["Surface"])
    m.surface_render_method = "BLENDED"
    m.use_backface_culling = True


def film_settings(scene, samples, width):
    """EEVEE, as the film is made: Cycles takes four minutes a frame here."""
    scene.render.engine = "BLENDER_EEVEE"
    scene.eevee.taa_render_samples = samples
    scene.eevee.use_raytracing = True
    # What is seen through is laid over what is behind it; left to EEVEE's default it is speckled.
    for m in bpy.data.materials:
        if m.name.startswith(("Haze", "Rain", "Pane")):
            m.surface_render_method = "BLENDED"
        elif m.name.startswith("Water"):
            film_water(m)
        if m.name.startswith("Rain"):
            b = m.node_tree.nodes["Principled BSDF"]
            b.inputs["Emission Color"].default_value = (0.8, 0.88, 1.0, 1)
            b.inputs["Emission Strength"].default_value = 0.22
        if m.name.startswith("Haze"):
            for n in m.node_tree.nodes:
                if n.type == "MATH":
                    n.inputs[1].default_value = 0.028
    grade(scene, width)


def grade(scene, width):
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.view_settings.exposure = 1.2
    scene.render.resolution_x, scene.render.resolution_y = width, width * 9 // 16


def render(samples, width, name="car"):
    scene = bpy.context.scene
    if name == "lit":
        # Daylight, for looking at the models.
        scene.world.node_tree.nodes["Background"].inputs["Strength"].default_value = 25.0
    cam = make_camera()
    data = cam.data
    if name == "hands":
        scene.world.node_tree.nodes["Background"].inputs["Strength"].default_value = 25.0
        data.angle = math.radians(26)
        cam.matrix_world = Matrix.Rotation(math.radians(17.0), 4, "Z") @ Matrix.Rotation(math.radians(90 - 27.0), 4, "X")
        data.dof.use_dof = False
    scene.render.engine = "CYCLES"
    if name == "eevee":
        scene.render.engine = "BLENDER_EEVEE"
        scene.eevee.taa_render_samples = samples
        scene.eevee.use_raytracing = True
    c = scene.cycles
    c.samples = samples
    c.use_adaptive_sampling = True
    c.adaptive_threshold = 0.03
    c.use_denoising = True
    c.denoiser = "OPENIMAGEDENOISE"
    c.max_bounces, c.transparent_max_bounces, c.transmission_bounces = 6, 24, 6
    c.sample_clamp_indirect = 3.0
    c.caustics_reflective = c.caustics_refractive = False
    grade(scene, width)
    os.makedirs(OUT, exist_ok=True)
    scene.render.filepath = os.path.join(OUT, name + ".png")
    bpy.ops.render.render(write_still=True)
    print("OPENING wrote", scene.render.filepath)


def main():
    """-- build | render [samples] [width] [car|lit|hands|eevee] | all: the scene is kept in Saved/OpeningPreview/car.blend."""
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ["all"]
    blend = os.path.join(OUT, "car.blend")
    os.makedirs(OUT, exist_ok=True)
    clock = time.time()

    def lap(what):
        nonlocal clock
        print("OPENING {}: {:.1f} s".format(what, time.time() - clock), flush=True)
        clock = time.time()
    if args[0] != "render":
        bpy.ops.wm.read_factory_settings(use_empty=True)
        place_hands(*build_hands())
        lap("hands")
        m = Mats()
        for stage in (build_dash, build_cluster, build_wheel, build_middle, build_frame, build_behind, build_outside_of_car, build_glass):
            stage(m)
            lap(stage.__name__)
        build_road()
        rain_mesh(RNG)
        build_haze()
        lap("road")
        build_lights()
        bpy.ops.wm.save_as_mainfile(filepath=blend)
        lap("saved")
    if args[0] != "build":
        bpy.ops.wm.open_mainfile(filepath=blend)
        render(int(args[1]) if len(args) > 1 else 96, int(args[2]) if len(args) > 2 else 1280, args[3] if len(args) > 3 else "car")
        lap("render")


if __name__ == "__main__":
    main()
