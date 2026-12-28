"""
The opening scene's film: the drive through the wood, out of the car of Tools/make_opening_car.py.

    blender --background --factory-startup --python Tools/make_opening_film.py -- build
    blender --background --factory-startup --python Tools/make_opening_film.py -- frames <first> <last> [width] [samples] [every]
    blender --background --factory-startup --python Tools/make_opening_film.py -- encode <first> <last>
    ... -- scene                 everything there is so far, with the sound and the subtitles: scene.mp4
    ... -- final                 the film's own frames, with rests for the card; goes on where it stopped
    ... -- film                  scene, out of the final frames: film.mp4
    ... -- film game             the same without the subtitles: opening.mp4, for Content/Movies

build keeps the scene in Saved/OpeningFilm/drive.blend; frames writes Saved/OpeningFilm/f_NNNN.png.

Nothing is keyed. Everything that moves is worked out from the frame's number (Drive.pose), so any
frame can be made on its own, and several runs can share the film between them.
"""
import math
import os
import random
import subprocess
import sys
import time

import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import blender_kit as K  # noqa: E402
import make_opening_car as Car  # noqa: E402

OUT = os.path.join(K.ROOT, "Saved", "OpeningFilm")
BLEND = os.path.join(OUT, "drive.blend")
FPS = 24
SPEED = 13.5            # metres a second: 30 miles an hour. Any faster and they are dots for half their second
LENGTH = 1100.0         # metres of road
START = 6.0
CALL_SECONDS = 24       # as many as make_opening_art.py draws of the call's timer
WIPE = 0.9             # seconds for the wipers to go up and come back
SWEEP = (174.0, 92.0)   # and between which angles (make_opening_car.WIPER_AT)
RAINS = 10
# The end of the drive: the strike that shows them lasts one second, and at EVENT + SHOWN all is black.
EVENT = 480
SHOWN = 24
FIGURES = os.path.join(OUT, "figures.blend")
CLOSEST = 4.5           # metres from his eye to them on the last frame; the bumper is at 2.6
DROPS = 5200


def wiper(t):
    """The wipers' angle at t seconds."""
    k = 0.5 - 0.5 * math.cos(2 * math.pi * t / WIPE)
    return SWEEP[0] + (SWEEP[1] - SWEEP[0]) * k


def since_wiped(angle, t):
    """How long before t the blade last went over this angle, and which pass that was."""
    k = np.clip((angle - SWEEP[0]) / (SWEEP[1] - SWEEP[0]), 0.0, 1.0)
    up = np.arccos(1 - 2 * k) / (2 * math.pi) * WIPE
    turn = np.floor(t / WIPE)
    best, which = np.full_like(up, 1e9), np.zeros_like(up)
    for n in (turn - 1, turn):
        for half, at in ((0, up), (1, WIPE - up)):
            age = t - (n * WIPE + at)
            better = (age >= 0) & (age < best)
            best, which = np.where(better, age, best), np.where(better, 2 * n + half, which)
    return best, which


def travelled(frame):
    """Metres down the road at a frame: one speed to the end, he never gets to the brake."""
    return START + SPEED * frame / FPS


def steering(y):
    """How far the wheel is turned, in degrees to the right, at y down the road: what the bend a few
    metres on asks of it, and the small corrections nobody drives without."""
    ahead = y + 5.0
    curve = Car.bend(ahead + 2.0) - 2.0 * Car.bend(ahead) + Car.bend(ahead - 2.0)
    # Wheelbase 2.7 m, sixteen of the wheel to one of the tyres. A third over that was too much for 30 mph.
    return math.degrees(curve / 4.0 * 2.7 * 16.0) + 0.7 * math.sin(y * 0.41) + 0.45 * math.sin(y * 0.93 + 1.7)


def strike(frame):
    """How bright the sky is, 0 to 1: a blow, a flicker, and held until the black."""
    k = frame - EVENT
    if not 0 <= k < SHOWN:
        return 0.0
    return (1.0, 1.0, 0.95, 0.55, 0.80, 1.0, 0.92, 0.85, 0.55, 0.75, 0.95, 0.90)[k] if k < 12 else 0.85 + 0.15 * math.sin(k * 2.4)


class Drive:
    def __init__(self):
        objects = bpy.data.objects
        self.lamps = [(o.data, o.data.energy) for o in objects if o.type == "LIGHT" and o.name.startswith(("beam", "far_beam"))]
        self.figures = [o for o in objects if o.name.startswith("opening_")]
        self.bolt, self.sun, self.fill = objects["bolt"], objects["strike_sun"], objects["strike_fill"]
        self.car = objects["Car"]
        self.trees = [o for o in objects if o.name.startswith("tree")]
        self.undergrowth = [o for o in objects if o.name.startswith("undergrowth")]
        self.undergrowth_y = [o.matrix_world.translation.y for o in self.undergrowth]
        for o in self.undergrowth:
            o.visible_shadow = False
        self.tree_y = [o.matrix_world.translation.y for o in self.trees]
        self.tree_off = [abs(o.matrix_world.translation.x - Car.bend(y)) for o, y in zip(self.trees, self.tree_y)]
        self.rains = [objects["rain_{}".format(i)] for i in range(RAINS)]
        self.wipers = [o for o in objects if o.name.startswith("wiper")]
        self.drops = objects["drops"]
        self.wheel = objects["SteeringWheel"]
        self.hands = [(o, "left" if o.name.startswith("left") else "right", Vector(o["forearm"])) for o in objects if "forearm" in o]
        self.phone = next(n for n in bpy.data.materials["Phone"].node_tree.nodes if n.type == "TEX_IMAGE")
        self.camera = objects["eye"]
        self.rest = self.camera.matrix_local.copy()
        self.ball = np.array([v.co[:] for v in bpy.data.meshes["drop_ball"].vertices], np.float32)
        self.ball_faces = np.array([p.vertices[:] for p in bpy.data.meshes["drop_ball"].polygons], np.int32)
        self.scatter()

    def scatter(self):
        rng = np.random.default_rng(1104)
        self.s, self.t = rng.uniform(-0.98, 0.98, DROPS), rng.uniform(0.04, 0.96, DROPS)
        self.size = 0.0007 + 0.0022 * rng.random(DROPS) ** 3.2
        self.when = rng.random(DROPS) ** 0.7
        self.stretch = rng.uniform(1.0, 1.45, DROPS)
        # Which blade clears each drop, and at which angle; nan where none does.
        self.angle = np.full(DROPS, np.nan)
        for foot, reach in Car.WIPERS:
            x, y = (self.s - foot) * 0.65, self.t * 0.95 - 0.0095
            r, a = np.hypot(x, y), np.degrees(np.arctan2(y, x))
            hit = (r > reach * 0.24) & (r < reach) & (a > SWEEP[1] - 3) & (a < SWEEP[0] + 3)
            self.angle = np.where(hit & np.isnan(self.angle), a, self.angle)

    def water(self, t, blades):
        """The drops on the glass at t: a blade takes what is under it, and the rain puts it back."""
        dry = np.isnan(self.angle)
        age, passed = since_wiped(np.where(dry, 100.0, self.angle), blades)
        # New drops land in new places after every pass.
        jitter = np.sin(np.arange(DROPS) * 12.9898 + passed * 78.233) * 43758.5453
        jitter = jitter - np.floor(jitter)
        there = dry | (age > jitter * WIPE * 1.1)
        s = np.where(dry, self.s, self.s + (jitter - 0.5) * 0.10)
        # What nothing wipes creeps up the glass on the wind, a little, the big ones first.
        creep = np.where(dry, ((self.when * 7.0 + t * 0.02 * (self.size / 0.002)) % 1.0) * 0.03, 0.0)
        tt = np.clip(self.t + creep, 0.04, 0.97)
        r = np.where(dry, self.size, self.size * 0.6 * np.clip(age / 0.12, 0.3, 1.0))
        keep = np.nonzero(there)[0]
        half = Car.SCREEN_FOOT[0] + (Car.SCREEN_HEAD[0] - Car.SCREEN_FOOT[0]) * tt
        bow = 1 - s * s
        y = Car.SCREEN_FOOT[1] + (Car.SCREEN_HEAD[1] - Car.SCREEN_FOOT[1]) * tt + 0.11 * bow * (1 - 0.35 * tt)
        z = Car.SCREEN_FOOT[2] + (Car.SCREEN_HEAD[2] - Car.SCREEN_FOOT[2]) * tt + 0.02 * bow * tt + 0.028 * np.sin(np.pi * tt)
        at = np.stack([Car.CAR + half * s, y, z], 1)[keep]
        r, stretch = r[keep], self.stretch[keep]
        rise = np.array([0, Car.SCREEN_HEAD[1] - Car.SCREEN_FOOT[1], Car.SCREEN_HEAD[2] - Car.SCREEN_FOOT[2]])
        rise /= np.linalg.norm(rise)
        out = np.array([0, -rise[2] * -1, -rise[1]])
        across = np.array([1.0, 0, 0])
        b = self.ball
        points = (at[:, None, :] + out * 0.0006
                  + across * (b[None, :, 0:1] * r[:, None, None])
                  + rise * (b[None, :, 1:2] * (r * stretch)[:, None, None])
                  + out * (np.maximum(b[None, :, 2:3], -0.12) * (r * 0.55)[:, None, None]))
        n, m = len(keep), len(b)
        faces = (self.ball_faces[None] + (np.arange(n) * m)[:, None, None]).reshape(-1)
        old = self.drops.data
        mesh = bpy.data.meshes.new("drops")
        mesh.vertices.add(n * m)
        mesh.vertices.foreach_set("co", points.astype(np.float32).ravel())
        count = n * len(self.ball_faces)
        mesh.loops.add(count * 3)
        mesh.loops.foreach_set("vertex_index", faces.astype(np.int32))
        mesh.polygons.add(count)
        mesh.polygons.foreach_set("loop_start", np.arange(0, count * 3, 3, dtype=np.int32))
        mesh.update(calc_edges=True)
        mesh.shade_smooth()
        mesh.materials.append(old.materials[0])
        self.drops.data = mesh
        bpy.data.meshes.remove(old)

    def pose(self, frame):
        t = frame / FPS
        y = travelled(frame)
        x = Car.bend(y) - Car.bend(0.0)
        slope = (Car.bend(y + 0.5) - Car.bend(y - 0.5))
        # The road's own unevenness, and the body leaning out of the bend.
        shake = random.Random(frame)
        bump = 0.006 * math.sin(t * 9.1) * math.sin(t * 2.3 + 1) + 0.0012 * shake.uniform(-1, 1)
        lean = math.radians(0.5) * math.sin(2 * math.pi * y / 170.0)
        self.car.matrix_world = (Matrix.Translation((x, y, bump)) @ Matrix.Rotation(-math.atan(slope), 4, "Z")
                                 @ Matrix.Rotation(lean + bump * 0.15, 4, "Y"))
        turned = steering(y)
        self.wheel.matrix_basis = Car.wheel_frame(turned)
        for o, which, forearm in self.hands:
            o.matrix_basis = Car.hand_matrix(which, forearm, turned)
        self.phone.image = bpy.data.images["call_{:02d}".format(min(CALL_SECONDS - 1, int(t)))]
        lit = strike(frame)
        for o in self.figures:
            o.hide_render = frame < EVENT
        self.bolt.hide_render = lit <= 0.0
        self.sun.data.energy, self.fill.data.energy = 1.3 * lit, 0.05 * lit
        self.sun.hide_render = self.fill.hide_render = lit <= 0.0
        scene = bpy.context.scene
        nodes = scene.world.node_tree.nodes
        nodes["SkyColour"].inputs[1].default_value = tuple(a + (b - a) * lit for a, b in zip((0.055, 0.075, 0.115, 1), (0.36, 0.46, 0.68, 1)))
        nodes["Background"].inputs["Strength"].default_value = 0.10 + 0.12 * lit
        # The eye is set for the dark, and shuts down against the strike.
        blow = max(0.0, 1.0 - (frame - EVENT) / 5.0) if frame >= EVENT else 0.0
        scene.view_settings.exposure = 1.2 - 0.95 * min(1.0, lit * 1.3) + 0.9 * blow
        # The lamps burned them white from close by; an eye would have shut down against it.
        gap = travelled(EVENT + SHOWN) + CLOSEST - y
        for lamp, full in self.lamps:
            lamp.energy = full * (min(1.0, max(0.035, (gap / 24.0) ** 2)) if frame >= EVENT else 1.0)
        # His head goes on a little after the car has moved.
        seat = Matrix.Translation((0.0015 * math.sin(t * 3.7), 0, -0.5 * bump))
        # USER: nothing of the camera's own in the strike, no zoom and no look up: he drives, and there they are.
        look = Matrix.Rotation(math.radians(0.35) * math.sin(t * 1.3), 4, "Z") @ self.rest
        self.camera.matrix_local = seat @ look
        # The trees were four fifths of a frame's time, nearly all of it their shadows: what the haze
        # hides is left out, and only the near ones throw any.
        for o, ty, off in zip(self.trees, self.tree_y, self.tree_off):
            ahead = ty - y
            hidden = not (-4 < ahead < 80) or off > 24
            if o.hide_render != hidden:
                o.hide_render = hidden
            if not hidden:
                o.visible_shadow = 3 < ahead < 40 and off < 14
                if "near" in o:
                    mesh = bpy.data.meshes[o["near" if ahead < 26 and off < 12 else "far"]]
                    if o.data is not mesh:
                        o.data = mesh
        for o, ty in zip(self.undergrowth, self.undergrowth_y):
            o.hide_render = not (-3 < ty - y < 48)
        pick = random.Random(frame * 7 + 1)
        chosen = pick.randrange(RAINS)
        for i, o in enumerate(self.rains):
            o.hide_render = i != chosen
        self.rains[chosen].location = (pick.uniform(-1.5, 1.5), pick.uniform(-0.4, 0.4), pick.uniform(-0.3, 0.3))
        for o in self.wipers:
            bpy.data.objects.remove(o)
        before = set(bpy.data.objects)
        # Down at the foot of the glass as the second runs out, not across the two of them.
        blades = t - EVENT / FPS - 0.80 + WIPE * 40
        Car.WIPER_AT = wiper(blades)
        Car.build_wipers(bpy.data.materials["Rubber"])
        self.wipers = [o for o in bpy.data.objects if o not in before]
        for o in self.wipers:
            o.parent = self.car
        self.water(t, blades)


def build():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    Car.place_hands(*Car.build_hands())
    m = Car.Mats()
    before = set(bpy.data.objects)
    Car.build_wheel(m)
    wheel = bpy.data.objects.new("SteeringWheel", None)
    bpy.context.scene.collection.objects.link(wheel)
    wheel.matrix_basis = Car.wheel_frame()
    for o in set(bpy.data.objects) - before - {wheel}:
        if not o.name.startswith(("column", "stalk")):
            o.parent, o.matrix_parent_inverse = wheel, Car.wheel_frame().inverted()
    for i in range(CALL_SECONDS):
        image = bpy.data.images.load(os.path.join(Car.GEN, "opening_phone", "{:02d}.png".format(i)))
        image.name, image.use_fake_user = "call_{:02d}".format(i), True
    for stage in (Car.build_dash, Car.build_cluster, Car.build_middle, Car.build_frame, Car.build_behind, Car.build_outside_of_car, Car.build_glass):
        stage(m)
    for i in range(RAINS):
        Car.rain_mesh(random.Random(i), "rain_{}".format(i))
    Car.build_haze()
    Car.build_lights()
    Car.make_camera("eye")
    car = bpy.data.objects.new("Car", None)
    for o in list(bpy.data.objects):
        if o is not car and o.parent is None:
            o.parent = car
    bpy.context.scene.collection.objects.link(car)
    import bmesh
    ball = bmesh.new()
    bmesh.ops.create_icosphere(ball, subdivisions=2, radius=1.0)
    mesh = bpy.data.meshes.new("drop_ball")
    ball.to_mesh(mesh)
    mesh.use_fake_user = True
    Car.build_road(LENGTH)
    on_the_road()
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=BLEND)


def on_the_road():
    """The two of them in his lane, and the strike beyond them."""
    from mathutils import Euler
    y = travelled(EVENT + SHOWN) + CLOSEST
    slope = Car.bend(y + 0.5) - Car.bend(y - 0.5)
    base = (Matrix.Translation((Car.bend(y) - 1.95, y, Car.GROUND + 0.012)) @ Matrix.Rotation(-math.atan(slope), 4, "Z"))
    with bpy.data.libraries.load(FIGURES, link=False) as (src, into):
        into.objects = [n for n in src.objects if n.startswith("opening_")]
    for o in into.objects:
        bpy.context.scene.collection.objects.link(o)
        o.matrix_world = base @ o.matrix_basis

    storm_sky()

    # The channel itself, well down the road over the trees, on the picture the game's own sky uses.
    m = bpy.data.materials.new("Bolt")
    m.use_nodes = True
    nodes, links = m.node_tree.nodes, m.node_tree.links
    nodes.clear()
    tex, part, clear, glow, both, out = (nodes.new("ShaderNode" + n) for n in ("TexImage", "SeparateColor", "BsdfTransparent", "Emission", "AddShader", "OutputMaterial"))
    tex.image = bpy.data.images.load(os.path.join(Car.GEN, "storm_bolts.png"))
    gain = nodes.new("ShaderNodeMath")
    gain.operation, gain.inputs[1].default_value = "MULTIPLY", 9.0
    # Its soft skirt is a few steps of an eight-bit picture: squared, they go under.
    sharp = nodes.new("ShaderNodeMath")
    sharp.operation, sharp.inputs[1].default_value = "POWER", 2.0
    links.new(tex.outputs["Color"], part.inputs[0])
    links.new(part.outputs["Green"], sharp.inputs[0])
    links.new(sharp.outputs[0], gain.inputs[0])
    links.new(gain.outputs[0], glow.inputs["Strength"])
    glow.inputs["Color"].default_value = (0.78, 0.86, 1.0, 1)
    links.new(clear.outputs[0], both.inputs[0])
    links.new(glow.outputs[0], both.inputs[1])
    links.new(both.outputs[0], out.inputs["Surface"])
    m.surface_render_method = "BLENDED"
    far = y + 170.0
    side = Matrix.Translation((Car.bend(y) + 13.0, far, 48.0)) @ Matrix.Rotation(math.radians(90), 4, "X")
    bolt = Car.picture("bolt", side, 100.0, 100.0, m)
    for loop, c in zip(bolt.data.uv_layers.active.data, ((0.5, 0.5), (1.0, 0.5), (1.0, 1.0), (0.5, 1.0))):
        loop.uv = c

    # What it throws: hard light from beyond them, and the rest of the sky's from over the car.
    for name, pitch, yaw, size in (("strike_sun", -52.0, 24.0, 1.0), ("strike_fill", 48.0, -20.0, 25.0)):
        o = Car.light(name, "SUN", 0.0, (0.74, 0.84, 1.0), Euler((math.radians(pitch), 0, math.radians(yaw))).to_matrix().to_4x4())
        o.data.angle = math.radians(size)
        o.data.use_shadow = name == "strike_sun"


def storm_sky():
    """The game's own cloud deck behind the wood: a flat layer overhead, crowding towards the horizon."""
    tree = bpy.context.scene.world.node_tree
    nodes, links = tree.nodes, tree.links
    way, part, lift, over, across, along, at, tex, dark, mix = (nodes.new("ShaderNode" + n) for n in (
        "TexCoord", "SeparateXYZ", "Math", "Math", "Math", "Math", "CombineXYZ", "TexImage", "MapRange", "MixRGB"))
    links.new(way.outputs["Generated"], part.inputs[0])
    lift.operation, lift.inputs[1].default_value = "ADD", 0.22
    links.new(part.outputs["Z"], lift.inputs[0])
    over.operation, over.inputs[0].default_value = "DIVIDE", 0.34
    links.new(lift.outputs[0], over.inputs[1])
    for node, axis in ((across, "X"), (along, "Y")):
        node.operation = "MULTIPLY"
        links.new(part.outputs[axis], node.inputs[0])
        links.new(over.outputs[0], node.inputs[1])
        links.new(node.outputs[0], at.inputs[axis])
    tex.image = bpy.data.images.load(os.path.join(Car.GEN, "storm_clouds.png"))
    tex.image.colorspace_settings.name = "Non-Color"
    links.new(at.outputs[0], tex.inputs["Vector"])
    links.new(tex.outputs["Color"], dark.inputs["Value"])
    dark.inputs["From Min"].default_value, dark.inputs["From Max"].default_value = 0.25, 0.75
    dark.inputs["To Min"].default_value, dark.inputs["To Max"].default_value = 1.5, 0.22
    mix.name = "SkyColour"
    mix.blend_type, mix.inputs[0].default_value = "MULTIPLY", 1.0
    links.new(dark.outputs[0], mix.inputs[2])
    links.new(mix.outputs[0], nodes["Background"].inputs["Color"])


def dipped_without_shadows():
    for o in bpy.data.objects:
        if o.type == "LIGHT" and o.name.startswith("beam"):
            o.data.use_shadow = False


def frames(first, last, width=1280, samples=24, every=1):
    bpy.ops.wm.open_mainfile(filepath=BLEND)
    scene = bpy.context.scene
    Car.film_settings(scene, samples, width)
    drive = Drive()
    dipped_without_shadows()
    for frame in range(first, last + 1, every):
        began = time.time()
        drive.pose(frame)
        posed = time.time()
        scene.render.filepath = os.path.join(OUT, "f_{:04d}.png".format(frame))
        bpy.ops.render.render(write_still=True)
        print("FILM {} posed {:.2f} s, rendered {:.1f} s".format(frame, posed - began, time.time() - posed), flush=True)


FINAL = os.path.join(OUT, "final")
HOT, COOL = 80, 62          # the card's own limit is 97; it is let down to COOL whenever it reaches HOT
REST_EVERY, REST = 45, 150  # and rests this many seconds after so many frames, hot or not


def heat():
    """The graphics card's temperature, or None where it cannot be asked."""
    try:
        return int(subprocess.run(["nvidia-smi", "--query-gpu=temperature.gpu", "--format=csv,noheader"],
                                  capture_output=True, text=True, timeout=20).stdout.split()[0])
    except (OSError, ValueError, IndexError, subprocess.TimeoutExpired):
        return None


def final(first=0, last=EVENT + SHOWN - 1, width=1280, samples=16, every=1):
    """The film itself, into Saved/OpeningFilm/final. Frames already there are left, so it can be
    stopped and started again; a frame gets its name only once it is whole."""
    os.makedirs(FINAL, exist_ok=True)
    wanted = [k for k in range(first, last + 1, every) if not os.path.exists(os.path.join(FINAL, "f_{:04d}.png".format(k)))]
    bpy.ops.wm.open_mainfile(filepath=BLEND)
    scene = bpy.context.scene
    Car.film_settings(scene, samples, width)
    drive = Drive()
    dipped_without_shadows()
    for i, frame in enumerate(wanted):
        began = time.time()
        drive.pose(frame)
        part = os.path.join(FINAL, "part.png")
        scene.render.filepath = part
        bpy.ops.render.render(write_still=True)
        os.replace(part, os.path.join(FINAL, "f_{:04d}.png".format(frame)))
        now = heat()
        print("FINAL {} ({} of {}) {:.1f} s, {} C".format(frame, i + 1, len(wanted), time.time() - began, now), flush=True)
        if (i + 1) % REST_EVERY == 0 and i + 1 < len(wanted):
            time.sleep(REST)
            print("FINAL rested, {} C".format(heat()), flush=True)
        elif now is not None and now >= HOT:
            waited = time.time()
            while time.time() - waited < 600 and (heat() or 0) > COOL:
                time.sleep(10)
            print("FINAL cooled {:.0f} s, {} C".format(time.time() - waited, heat()), flush=True)
    print("FINAL done", flush=True)


def encode(first, last, name="test"):
    """The frames as they are, into Saved/OpeningFilm/<name>.mp4 (H.264, no sound)."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    names = ["f_{:04d}.png".format(k) for k in range(first, last + 1)]
    strip = scene.sequence_editor_create().strips.new_image("film", os.path.join(OUT, names[0]), 1, 1)
    for n in names[1:]:
        strip.elements.append(n)
    r = scene.render
    r.resolution_x, r.resolution_y = strip.elements[0].orig_width, strip.elements[0].orig_height
    r.fps, r.fps_base = FPS, 1.0
    scene.frame_start, scene.frame_end = 1, len(names)
    scene.view_settings.view_transform = "Standard"
    scene.sequencer_colorspace_settings.name = "sRGB"
    if hasattr(r.image_settings, "media_type"):
        r.image_settings.media_type = "VIDEO"
    r.image_settings.file_format = "FFMPEG"
    r.ffmpeg.format, r.ffmpeg.codec = "MPEG4", "H264"
    r.ffmpeg.constant_rate_factor = "HIGH"
    r.ffmpeg.audio_codec = "NONE"
    r.filepath = os.path.join(OUT, name + ".mp4")
    bpy.ops.render.render(animation=True)
    print("FILM wrote", r.filepath, flush=True)


def scene_clip(name="scene", start=0.0, width=960, source=OUT, lines=True, sound="opening"):
    """The whole scene as it stands, for looking at: black, the drive, the strike and black;
    make_opening_sound's track under it and the lines as subtitles."""
    import make_opening_sound as Sound
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    r = scene.render
    r.resolution_x, r.resolution_y, r.fps, r.fps_base = width, width * 9 // 16, FPS, 1.0
    strips = scene.sequence_editor_create().strips

    def at(seconds):
        return 1 + round(seconds * FPS)

    # Runs of frames of one size each; a frame that was not rendered is the one before it again.
    runs, last = [], None
    built = os.path.getmtime(os.path.join(OUT, "drive.blend"))
    for k in range(Sound.SKIP, EVENT + SHOWN):
        path = os.path.join(source, "f_{:04d}.png".format(k))
        # Older than the scene it was made from: a frame of some earlier road.
        if os.path.exists(path) and os.path.getmtime(path) > built:
            with open(path, "rb") as f:
                size = int.from_bytes(f.read(24)[16:20], "big")
            last = (os.path.basename(path), size)
        if last is None:
            continue
        if not runs or runs[-1][1] != last[1]:
            runs.append((k, last[1], []))
        runs[-1][2].append(last[0])
    for first, size, names in runs:
        strip = strips.new_image("drive", os.path.join(source, names[0]), 1, at(Sound.DRIVE) + first - Sound.SKIP)
        for n in names[1:]:
            strip.elements.append(n)
        strip.transform.scale_x = strip.transform.scale_y = width / size
        if first == Sound.SKIP:
            strip.blend_type = "ALPHA_OVER"
            strip.blend_alpha = 0.0
            strip.keyframe_insert("blend_alpha", frame=at(Sound.DRIVE))
            strip.blend_alpha = 1.0
            strip.keyframe_insert("blend_alpha", frame=at(Sound.DRIVE) + FPS)

    for at_line, seconds, _, words in Sound.LINES if lines else ():
        text = strips.new_effect("line", "TEXT", 5, at(at_line), length=round(seconds * FPS))
        text.text, text.font_size = words, width / 36
        text.location = (0.5, 0.07)
        text.anchor_x, text.anchor_y = "CENTER", "BOTTOM"
        text.use_shadow = True
        text.blend_type = "ALPHA_OVER"
    strips.new_sound("sound", os.path.join(OUT, sound + ".wav"), 7, 1)

    scene.frame_start, scene.frame_end = at(start), at(Sound.END) - 1
    scene.view_settings.view_transform = "Standard"
    scene.sequencer_colorspace_settings.name = "sRGB"
    if hasattr(r.image_settings, "media_type"):
        r.image_settings.media_type = "VIDEO"
    r.image_settings.file_format = "FFMPEG"
    r.ffmpeg.format, r.ffmpeg.codec, r.ffmpeg.constant_rate_factor = "MPEG4", "H264", "HIGH"
    r.ffmpeg.audio_codec, r.ffmpeg.audio_bitrate = "AAC", 192
    r.filepath = os.path.join(OUT, name + ".mp4")
    bpy.ops.render.render(animation=True)
    # Stills of it, to look at without playing it.
    if hasattr(r.image_settings, "media_type"):
        r.image_settings.media_type = "IMAGE"
    r.image_settings.file_format = "PNG"
    for i, seconds in enumerate((Sound.DRIVE + 3, Sound.LINES[2][0] + 1, Sound.BLACK - 0.1, Sound.IMPACT)):
        scene.frame_set(at(seconds))
        r.filepath = os.path.join(OUT, "look_{}.png".format(i))
        bpy.ops.render.render(write_still=True)
    print("FILM wrote", name, flush=True)


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:]
    if args[0] == "build":
        build()
    elif args[0] == "final":
        final(*[int(a) for a in args[1:]])
    elif args[0] == "scene":
        scene_clip(*args[1:2], *[float(a) for a in args[2:3]])
    elif args[0] == "film":
        # For the game: it writes the lines itself, so that they follow its own settings.
        game = "game" in args[1:]
        scene_clip("opening" if game else "film", 0.0, 1280, os.path.join(OUT, "final"), not game)
    elif args[0] == "end":
        # The end of it with another sound, to choose one: end <sound> [start seconds]
        scene_clip("end_" + args[1], float((args[2:3] or ["17"])[0]), 640, os.path.join(OUT, "final"), True, args[1])
    elif args[0] == "encode":
        encode(int(args[1]), int(args[2]))
    else:
        frames(*[int(a) for a in args[1:]])
