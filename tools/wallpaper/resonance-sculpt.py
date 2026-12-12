# "Resonance Glass", second pass: keeps the original Sphere Glass sculpture (tools/wallpaper/sphere-glass.py)
# and changes it a little at a time instead of rebuilding it: every surface becomes real glass with
# volume, the one curve that read as a light trail goes, the curves that pass through each other are
# moved apart, and the whole is rendered with Cycles so the glass refracts through all its layers.
# The brief is tools/wallpaper/resonance-sculpt.json.
#
#   blender -b tools/wallpaper/out/SphereGlass.blend --python tools/wallpaper/resonance-sculpt.py -- \
#       OUT.png [--variant 1|2|3] [--preview] [--samples N] [--save FILE.blend]
#
# Variants (all on the same base):
#   1  faithful: the original sculpture, only corrected
#   2  twist:    the hero sheet twists further along its length, the loop and the back arc turn
#   3  orbit:    the loop grows into a ribbon orbiting the hero, the back ribbon goes deeper
#
# The opened file is copied to *_backup.blend first and never saved over.
import math
import os
import shutil
import sys

import bmesh
import bpy
from mathutils import Euler, Vector
from mathutils.bvhtree import BVHTree

if bpy.app.version < (4, 2, 0):
    sys.exit("resonance-sculpt.py needs Blender 4.2 or newer")

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []


def option(name, default=None):
    if name in argv:
        i = argv.index(name)
        v = argv[i + 1]
        del argv[i:i + 2]
        return v
    return default


variant = int(option("--variant", "1"))
samples = option("--samples")
save_as = option("--save")
preview = "--preview" in argv
if preview:
    argv.remove("--preview")
out = argv[0] if argv else "/tmp/resonance-sculpt.png"
scene = bpy.context.scene


def hexc(h, a=1.0):
    h = h.lstrip("#")
    srgb = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    lin = [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in srgb]
    return (*lin, a)


# ------------------------------------------------------------------ inspect, back up
src = bpy.data.filepath
curves = {o.name: o for o in scene.objects if o.type == "CURVE" and not o.hide_render}
print("BASE", src, sorted(curves))
for needed in ("Hero", "Loop", "Arc", "Back arc", "Back ribbon"):
    if needed not in curves:
        sys.exit(f"{src} is not the Sphere Glass scene: no curve {needed!r}")
if src:
    root, ext = os.path.splitext(src)
    if not os.path.exists(root + "_backup" + ext):
        shutil.copy2(src, root + "_backup" + ext)

# ------------------------------------------------------------------ 1. one curve less (about 15 %)
# The thin straight rod across the front read as a light trail, not as part of the sculpture.
for name in ("Streak",):
    if name in curves:
        bpy.data.objects.remove(curves.pop(name))
print("REMOVED Streak;", len(curves), "curves left")

# ------------------------------------------------------------------ 2. glass with volume everywhere


def glass(mat, tint, rough, absorb, density, ior=1.47):
    """Turns a material (glass or the old chrome) into optical glass with a coloured body."""
    mat.use_nodes = True
    nt = mat.node_tree
    p = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    o = next(n for n in nt.nodes if n.type == "OUTPUT_MATERIAL")
    vals = {
        "Base Color": hexc(tint), "Metallic": 0.0, "Roughness": rough, "IOR": ior, "Transmission Weight": 1.0,
        "Specular IOR Level": 0.5, "Coat Weight": 0.1, "Coat Roughness": 0.05, "Coat Tint": (1, 1, 1, 1),
        "Transmission Dispersion Abbe Number": 55.0, "Transmission Dispersion Scale": 0.3,
    }
    for k, v in vals.items():
        p.inputs[k].default_value = v
    for n in [n for n in nt.nodes if n.type == "VOLUME_ABSORPTION"]:
        nt.nodes.remove(n)
    va = nt.nodes.new("ShaderNodeVolumeAbsorption")
    va.inputs["Color"].default_value = hexc(absorb)
    va.inputs["Density"].default_value = density
    nt.links.new(va.outputs[0], o.inputs["Volume"])


MATS = bpy.data.materials
glass(MATS["Glass"], "#eef4ff", 0.03, "#2a6fd0", 0.10)             # the hero: clear, a blue body
glass(MATS["Deep glass"], "#dfe9ff", 0.05, "#174B9E", 0.22)        # deeper blue glass
glass(MATS["Blue chrome"], "#e4edff", 0.06, "#245BB5", 0.16)       # was metal: now cobalt glass
glass(MATS["Dark chrome"], "#c9d6ee", 0.12, "#102E68", 0.30)       # was dark metal: smoky deep-blue glass

# ------------------------------------------------------------------ 3. variations (small, incremental)


def tilt_ramp(ob, a0, a1):
    sp = ob.data.splines[0]
    pts = sp.bezier_points if sp.type == "BEZIER" else sp.points
    n = len(pts)
    for i, p in enumerate(pts):
        t = i / (n - 1)
        p.tilt = math.radians(a0 + (a1 - a0) * t * t * (3 - 2 * t))


def nudge(ob, d):
    ob.location = ob.location + Vector(d)


if variant == 2:
    tilt_ramp(curves["Hero"], -10, 75)            # a gradual quarter-turn along the sheet
    tilt_ramp(curves["Back arc"], 0, -40)
    loop = curves["Loop"]
    loop.rotation_euler = Euler((math.radians(18), math.radians(-12), 0))
elif variant == 3:
    loop = curves["Loop"]
    loop.scale = (1.3, 1.3, 1.3)                  # an orbit around the hero, not a ring on it
    loop.rotation_euler = Euler((math.radians(-14), 0, math.radians(10)))
    nudge(curves["Back ribbon"], (0, 5, 0))       # deeper: more distance between the layers
    sp = curves["Arc"].data.splines[0]
    for i, r in enumerate((0.35, 0.7, 1.15, 0.9, 0.45)[:len(sp.bezier_points)]):
        sp.bezier_points[i].radius = r             # asymmetric swell instead of an even taper
    tilt_ramp(curves["Hero"], -20, 45)

# ------------------------------------------------------------------ 4. no curve may pass through another
# Crossings on screen are fine (they are at different depths); meshes cutting into each other are not.
# The smaller of the two moves back, a step at a time, until they are clear.


def world_tree(o, dg):
    """A BVH of the object's evaluated surface in world space (FromObject would give local space)."""
    ev = o.evaluated_get(dg)
    me = ev.to_mesh()
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.transform(o.matrix_world)
    t = BVHTree.FromBMesh(bm)
    bm.free()
    ev.to_mesh_clear()
    return t


def overlaps(a, b):
    dg = bpy.context.evaluated_depsgraph_get()
    dg.update()
    return bool(world_tree(a, dg).overlap(world_tree(b, dg)))


def size(o):
    return o.data.bevel_depth * max(o.scale)


names = sorted(curves)
for i, a in enumerate(names):
    for b in names[i + 1:]:
        A, B = curves[a], curves[b]
        if not overlaps(A, B):
            continue
        mover = A if size(A) < size(B) else B
        moved = 0.0
        while overlaps(A, B) and moved < 12.0:
            nudge(mover, (0, 0.25, 0))
            moved += 0.25
        state = "clear" if not overlaps(A, B) else "STILL INTERSECTING"
        print(f"FIX {a} x {b}: moved {mover.name} back {moved:.2f} -> {state}")
        if state != "clear":
            sys.exit(f"could not separate {a} and {b}")
print("CHECK intersections: none")

# ------------------------------------------------------------------ 5. light: softer edges, no flat strips
# The lamps light the glass but are not mirrored in it (a lamp in a mirror is a flat strip); the room
# (the world) does the reflections. Its hottest bands come down a little so edges glow instead of
# drawing neon lines.
for o in scene.objects:
    if o.type == "LIGHT":
        o.visible_glossy = False
        o.data.energy *= 0.5      # Cycles carries their light much further than EEVEE did
w = scene.world.node_tree
for n in w.nodes:
    if n.type == "MATH" and n.operation == "MULTIPLY" and any(l.to_node.type == "BACKGROUND" for l in n.outputs[0].links):
        v = n.inputs[1].default_value
        if v > 5:
            n.inputs[1].default_value = v * 0.6
if "Backplate" in bpy.data.objects:
    bp = bpy.data.objects["Backplate"]
    bp.visible_glossy = False     # the blurred wall shows behind and through the glass, not in it

# ------------------------------------------------------------------ 6. camera: the original one
cd = scene.camera.data
cd.dof.aperture_fstop = 0.18    # Cycles has no blur cap: this matches the old soft depth

# ------------------------------------------------------------------ 7. Cycles
r = scene.render
r.engine = "CYCLES"
r.resolution_x, r.resolution_y = 3840, 2160
r.resolution_percentage = 50 if preview else 100
r.image_settings.file_format = "PNG"
r.image_settings.color_depth = "16"
cy = scene.cycles
prefs = bpy.context.preferences.addons["cycles"].preferences
for kind in ("OPTIX", "CUDA"):
    prefs.compute_device_type = kind
    prefs.refresh_devices()
    if any(d.type == kind for d in prefs.devices):
        for d in prefs.devices:
            d.use = d.type == kind
        cy.device = "GPU"
        break
cy.samples = int(samples) if samples else (128 if preview else 512)
cy.use_adaptive_sampling = True
cy.use_denoising = True
cy.denoiser = "OPENIMAGEDENOISE"
cy.max_bounces = 16
cy.transmission_bounces = 12
cy.glossy_bounces = 8
cy.transparent_max_bounces = 16
cy.volume_bounces = 1
cy.caustics_reflective = cy.caustics_refractive = False
cy.sample_clamp_indirect = 6.0
vs = scene.view_settings
vs.view_transform = "AgX"
vs.look = "AgX - Medium High Contrast"
vs.exposure = -0.25

# post: the old bloom and glow, gentler (the despeckle is for EEVEE's noise; Cycles denoises)
g = scene.compositing_node_group
if g:
    for n in g.nodes:
        if n.bl_idname == "CompositorNodeGlare":
            n.inputs["Strength"].default_value = 0.35
            n.inputs["Threshold"].default_value = 0.9
        if n.bl_idname == "ShaderNodeMix" and n.blend_type == "ADD":
            n.inputs["Factor"].default_value = 0.18
        if n.bl_idname == "ShaderNodeMix" and n.blend_type == "MULTIPLY":
            n.inputs["Factor"].default_value = 0.25
        if n.bl_idname == "CompositorNodeBlur" and n.inputs["Size"].default_value[0] < 3840 * 0.05:
            k = int(3840 * r.resolution_percentage / 100 * 0.018)
            n.inputs["Size"].default_value = (k, k)

if save_as:
    bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(save_as), copy=True)
r.filepath = out
bpy.ops.render.render(write_still=True)
print("WROTE", out)
