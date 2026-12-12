# Velocity OS default wallpaper "Sphere Glass": swirling tubes of glass and polished metal in a blue
# room lit by hot orange strips, rendered with EEVEE. Builds the whole scene from nothing, so the
# picture can be remade (or changed) any time:
#
#   blender -b --factory-startup --python tools/wallpaper/sphere-glass.py -- OUT.png [WIDTH HEIGHT] [--blend FILE] [--samples N] [--no-render]
#
# --blend also saves the scene, to open in Blender (or drive through Blender MCP) and tweak by hand.
#
# How the look is made, given what EEVEE can do: the reflections come mostly from the world, a
# procedural "HDRI" of soft blue panels, hot orange bands and thin white strips (EEVEE reflects the
# world everywhere, unlike objects off screen). The camera does not see that world: it sees a calm
# dark-blue backplate. EEVEE refracts through one layer of glass only, so the tubes at the back are
# polished metal and only the ones in front are glass.
import math
import sys

import bpy
from mathutils import Vector

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []


def option(name, default=None):
    if name in argv:
        i = argv.index(name)
        v = argv[i + 1]
        del argv[i:i + 2]
        return v
    return default


blend = option("--blend")
no_render = "--no-render" in argv
if no_render:
    argv.remove("--no-render")
samples = int(option("--samples", "128"))
out = argv[0] if argv else "/tmp/sphere-glass.png"
W = int(argv[1]) if len(argv) > 1 else 5120
H = int(argv[2]) if len(argv) > 2 else 2880

# ------------------------------------------------------------------ an empty scene
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "BLENDER_EEVEE"
scene.render.resolution_x, scene.render.resolution_y = W, H
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_depth = "8"
scene.render.dither_intensity = 1.0   # no banding in the dark gradients once it is a JPEG
scene.view_settings.view_transform = "AgX"
scene.view_settings.look = "AgX - High Contrast"
ee = scene.eevee
ee.taa_render_samples = samples
ee.use_raytracing = True
ee.ray_tracing_method = "SCREEN"
ee.ray_tracing_options.resolution_scale = "1"
ee.ray_tracing_options.screen_trace_quality = 1.0
ee.use_fast_gi = True
ee.bokeh_max_size = W * 0.12          # let the out-of-focus tubes blur all the way (the default caps it)
ee.bokeh_threshold = 4.0
ee.use_shadows = True
# 5K needs more shadow pages than the default pool (missing pages show as dark blocks); the lights
# are big and soft, so coarser shadow maps lose nothing
ee.shadow_pool_size = "1024"
ee.shadow_resolution_scale = 0.5


def hexc(h, a=1.0):
    h = h.lstrip("#")
    srgb = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    lin = [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in srgb]
    return (*lin, a)


# ------------------------------------------------------------------ the world: a procedural HDRI
world = bpy.data.worlds.new("Room")
scene.world = world
world.use_nodes = True
N, L = world.node_tree.nodes, world.node_tree.links
N.clear()
coord = N.new("ShaderNodeTexCoord")
xyz = N.new("ShaderNodeSeparateXYZ")
L.new(coord.outputs["Generated"], xyz.inputs[0])   # the direction looked in


def math_node(op, a, b=None, clamp=False):
    m = N.new("ShaderNodeMath")
    m.operation = op
    m.use_clamp = clamp
    for k, v in enumerate((a, b)):
        if v is None:
            continue
        if isinstance(v, (int, float)):
            m.inputs[k].default_value = v
        else:
            L.new(v, m.inputs[k])
    return m.outputs[0]


def band(sock, center, width, sharp=2.0):
    """1 at `center`, falling to 0 at `width` away (sharper with a higher `sharp`)."""
    d = math_node("ABSOLUTE", math_node("SUBTRACT", sock, center))
    t = math_node("SUBTRACT", 1.0, math_node("DIVIDE", d, width), clamp=True)
    return math_node("POWER", t, sharp)


def side(sock, edge, soft=0.25):
    """0 below `edge`, 1 above it, with a soft step."""
    return math_node("MULTIPLY", math_node("ADD", math_node("SUBTRACT", sock, edge), soft), 1 / (2 * soft), clamp=True)


X, Y, Z = xyz.outputs["X"], xyz.outputs["Y"], xyz.outputs["Z"]
lights = []   # (mask socket, colour, strength)
# the room: a deep blue all round, brighter overhead
lights.append((None, "#06142c", 1.0))
lights.append((math_node("POWER", math_node("ADD", Z, 0.0, clamp=True), 0.7), "#2f7fe0", 1.0))
# a wide pale-blue softbox high on the left and behind the camera
lights.append((math_node("MULTIPLY", band(Z, 0.55, 0.35), side(math_node("MULTIPLY", X, -1.0), -0.1)), "#9fd2ff", 1.3))
# hot orange: a band just under the horizon on the right, and a lower one all round
lights.append((math_node("MULTIPLY", band(Z, -0.08, 0.14, 1.5), side(X, 0.05)), "#ff6a12", 22.0))
lights.append((band(Z, -0.45, 0.12, 1.5), "#ff8a2a", 5.0))
# and a warm glow behind the camera, low down: the faces turned to us mirror it
lights.append((math_node("MULTIPLY", band(Z, -0.05, 0.3, 1.5), side(math_node("MULTIPLY", Y, -1.0), 0.1, 0.4)),
               "#ff7418", 9.0))
# thin white strips for crisp highlight lines
lights.append((band(Z, 0.28, 0.035, 1.0), "#ffffff", 9.0))
lights.append((math_node("MULTIPLY", band(X, -0.65, 0.04, 1.0), side(Z, -0.2)), "#e8f4ff", 6.0))

env = None
for mask, colour, strength in lights:
    bg = N.new("ShaderNodeBackground")
    bg.inputs["Color"].default_value = hexc(colour)
    if mask is None:
        bg.inputs["Strength"].default_value = strength
    else:
        L.new(math_node("MULTIPLY", mask, strength), bg.inputs["Strength"])
    if env is None:
        env = bg.outputs[0]
    else:
        add = N.new("ShaderNodeAddShader")
        L.new(env, add.inputs[0])
        L.new(bg.outputs[0], add.inputs[1])
        env = add.outputs[0]

wout = N.new("ShaderNodeOutputWorld")
L.new(env, wout.inputs["Surface"])

# ------------------------------------------------------------------ materials


def glass(name, tint, rough=0.02):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = hexc(tint)
    p.inputs["Roughness"].default_value = rough
    p.inputs["IOR"].default_value = 1.6
    p.inputs["Specular IOR Level"].default_value = 0.85   # more mirror than real glass: the room shows in it
    p.inputs["Transmission Weight"].default_value = 1.0
    p.inputs["Coat Weight"].default_value = 0.25
    p.inputs["Coat Roughness"].default_value = 0.0
    if hasattr(m, "use_raytrace_refraction"):
        m.use_raytrace_refraction = True
    if hasattr(m, "thickness_mode"):
        m.thickness_mode = "VELOCITY"
    return m


def metal(name, tint, rough=0.06):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = hexc(tint)
    p.inputs["Metallic"].default_value = 1.0
    p.inputs["Roughness"].default_value = rough
    p.inputs["Coat Weight"].default_value = 1.0
    p.inputs["Coat Roughness"].default_value = 0.02
    p.inputs["Coat Tint"].default_value = hexc("#cfe6ff")
    return m


GLASS = glass("Glass", "#c8d6ff")   # a neutral tint: cyan glass turns the orange light green
GLASS_DEEP = glass("Deep glass", "#8ea6f2", 0.03)
CHROME = metal("Blue chrome", "#6f9cc8")
CHROME_DARK = metal("Dark chrome", "#2c4f78", 0.1)

# ------------------------------------------------------------------ the backplate
# What the camera sees behind everything: a wall painted with the room's light, soft bands of orange
# and white over a deep blue with a pale glow at the top left. It is far behind the focus, so the
# depth of field turns it into a blurred backdrop of light. A wall rather than the world: EEVEE's
# probes count as camera rays, so a camera-only world would leave the reflections dark. The probes
# skip it, so it never shows up in the glass.
def backplate():
    m = bpy.data.materials.new("Backplate")
    m.use_nodes = True
    n, l = m.node_tree.nodes, m.node_tree.links
    n.clear()

    def op(kind, a, b=None, clamp=False):
        x = n.new("ShaderNodeMath")
        x.operation = kind
        x.use_clamp = clamp
        for k, v in enumerate((a, b)):
            if v is None:
                continue
            if isinstance(v, (int, float)):
                x.inputs[k].default_value = v
            else:
                l.new(v, x.inputs[k])
        return x.outputs[0]

    def soft(d, width, sharp=2.0):   # 1 where d = 0, 0 from `width` away
        return op("POWER", op("SUBTRACT", 1.0, op("DIVIDE", op("ABSOLUTE", d), width), clamp=True), sharp)

    tc = n.new("ShaderNodeTexCoord")
    sep = n.new("ShaderNodeSeparateXYZ")
    l.new(tc.outputs["Object"], sep.inputs[0])
    X, Z = sep.outputs["X"], sep.outputs["Z"]

    def wave(z0, amp, freq, phase):   # distance from the line z = z0 + amp sin(freq x + phase)
        return op("SUBTRACT", Z, op("ADD", op("MULTIPLY", op("SINE", op("ADD", op("MULTIPLY", X, freq), phase)), amp), z0))

    # the deep blue, lighter towards the top right
    ramp = n.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].color = hexc("#030a1c")
    ramp.color_ramp.elements[1].color = hexc("#0e3c7c")
    l.new(op("MULTIPLY", op("ADD", op("ADD", X, Z), 40.0), 1 / 100, clamp=True), ramp.inputs[0])
    colour = ramp.outputs["Color"]
    glow_dist = n.new("ShaderNodeVectorMath")
    glow_dist.operation = "DISTANCE"
    glow_dist.inputs[1].default_value = (-16.0, 0.0, 13.0)
    l.new(tc.outputs["Object"], glow_dist.inputs[0])
    layers = [
        (soft(glow_dist.outputs["Value"], 24.0, 2.5), "#5aa6f0", 0.9),            # pale blue glow, top left
        (soft(wave(-5.0, 4.5, 0.085, 0.4), 4.5, 1.6), "#ff6a16", 1.5),           # the wide orange band
        (op("MULTIPLY", soft(wave(-15.0, 3.0, 0.07, 2.0), 2.6, 1.6), op("ADD", op("MULTIPLY", X, 0.05), 0.6, clamp=True)),
         "#ff8a2c", 1.1),                                                       # a lower one, on the right
        (soft(wave(7.0, 4.0, 0.06, -0.8), 0.9, 1.2), "#e4f1ff", 1.4),             # a thin white line
    ]
    for mask, hexcol, strength in layers:
        mix = n.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        mix.blend_type = "ADD"
        l.new(op("MULTIPLY", mask, strength), mix.inputs["Factor"])
        l.new(colour, mix.inputs["A"])
        mix.inputs["B"].default_value = hexc(hexcol)
        colour = mix.outputs["Result"]
    em = n.new("ShaderNodeEmission")
    o = n.new("ShaderNodeOutputMaterial")
    l.new(colour, em.inputs["Color"])
    l.new(em.outputs[0], o.inputs["Surface"])
    me = bpy.data.meshes.new("Backplate")
    me.from_pydata([(-60, 0, -35), (60, 0, -35), (60, 0, 35), (-60, 0, 35)], [], [(0, 1, 2, 3)])
    ob = bpy.data.objects.new("Backplate", me)
    ob.location = (0, 40, 0)
    ob.data.materials.append(m)
    for flag in ("hide_probe_volume", "hide_probe_sphere", "hide_probe_plane"):
        if hasattr(ob, flag):
            setattr(ob, flag, True)
    ob.visible_shadow = False
    scene.collection.objects.link(ob)


backplate()

# ------------------------------------------------------------------ the tubes
# Each tube: a smooth path, a radius along it (thin at the ends, swelling in the middle) and how
# flat its cross-section is (1 round, less for a ribbon). Coordinates: x right, y away from the
# camera, z up; the camera is at y = -24 looking along +y.


def tube(name, pts, radius, mat, flat=1.0, radii=None, tilts=None):
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "3D"
    cu.resolution_u = 48
    cu.bevel_mode = "ROUND"
    cu.bevel_depth = radius
    cu.bevel_resolution = 20
    cu.use_fill_caps = True
    cu.twist_mode = "MINIMUM"
    sp = cu.splines.new("BEZIER")
    sp.bezier_points.add(len(pts) - 1)
    n = len(pts)
    for i, (bp, p) in enumerate(zip(sp.bezier_points, pts)):
        bp.co = Vector(p)
        bp.handle_left_type = bp.handle_right_type = "AUTO"
        if tilts:
            bp.tilt = math.radians(tilts[i])
        if radii:
            bp.radius = radii[i]
        else:   # taper to the ends
            t = i / (n - 1)
            bp.radius = 0.35 + 0.65 * math.sin(math.pi * t)
    ob = bpy.data.objects.new(name, cu)
    scene.collection.objects.link(ob)
    ob.data.materials.append(mat)
    if flat != 1.0:
        # a ribbon: squash the cross-section (the bevel object would twist; this keeps it simple)
        prof = bpy.data.curves.new(name + " profile", "CURVE")
        prof.dimensions = "2D"
        ps = prof.splines.new("NURBS")
        k = 24
        ps.points.add(k - 1)
        for j in range(k):
            a = 2 * math.pi * j / k
            ps.points[j].co = (radius * math.cos(a), radius * flat * math.sin(a), 0, 1)
        ps.use_cyclic_u = True
        ps.order_u = 4
        po = bpy.data.objects.new(name + " profile", prof)
        scene.collection.objects.link(po)
        po.hide_render = po.hide_viewport = True
        cu.bevel_mode = "OBJECT"
        cu.bevel_object = po
    return ob


# Seen from the camera (y = -24), the frame at y = 0 is about 23 wide and 13 high; at y = 20, 41 x 23.
# the back: big dark shapes far behind, soft with depth of field, so the backdrop is never empty
tube("Back ribbon", [(-26, 20, -12), (-12, 19, 1), (2, 21, 6), (14, 19, -2), (28, 20, 10)], 6.0, CHROME_DARK, flat=0.3,
     tilts=[0, 25, 50, 20, 0])
tube("Back arc", [(-24, 14, 14), (-10, 12, 7), (6, 15, 11), (24, 12, -2)], 3.2, CHROME, flat=0.6)
# the hero: a wide sheet of glass rolling up from the bottom left to the top right, twisting as it goes
tube("Hero", [(-15, 0, -10), (-8, 1, -4.5), (-2, 2, -0.5), (4, 1, 2.0), (10, 2, 5.0), (17, 3, 10)], 3.6, GLASS,
     flat=0.7, radii=[0.6, 0.9, 1.0, 1.0, 0.9, 0.7], tilts=[-20, 10, 45, 80, 110, 130])
# a fat tube of blue metal falling the other way, behind the sheet
tube("Arc", [(-16, 6, 9), (-8, 5, 5.5), (-1, 7, 1.0), (6, 5, -3.5), (16, 6, -9)], 1.9, CHROME,
     radii=[0.6, 1.0, 1.0, 1.0, 0.6])
# a glass loop on the right that the sheet passes through
loop_pts = []
for i in range(9):
    a = 2 * math.pi * i / 8 * 0.92 + 0.9
    loop_pts.append((6.0 + 3.6 * math.cos(a), 1.0 + 2.2 * math.sin(a), -0.5 + 3.0 * math.sin(a)))
tube("Loop", loop_pts, 1.0, CHROME, radii=[0.35, 0.8, 1, 1, 1, 1, 1, 0.8, 0.35])
# a thin fast streak in front
tube("Streak", [(-16, -6, 3), (-8, -5, 1.2), (0, -6, -1.6), (8, -5, -3.0), (16, -4, -2)], 0.45, GLASS)
# out of focus in front: a blur of glass across the bottom left corner
tube("Near", [(-12, -15, -4.5), (-6, -14, -3.2), (0, -15, -4.4), (6, -14, -6)], 1.4, GLASS_DEEP, flat=0.7)

# ------------------------------------------------------------------ lights (for the sharp highlights)


def area(name, loc, look_at, size, colour, power):
    ld = bpy.data.lights.new(name, "AREA")
    ld.shape = "ELLIPSE"
    ld.size, ld.size_y = size
    # light only, no mirror image: a lamp seen in glass is a flat blot (the world does the reflections)
    ld.specular_factor = 0.0
    ld.color = hexc(colour)[:3]
    ld.energy = power
    if hasattr(ld, "shadow_maximum_resolution"):
        ld.shadow_maximum_resolution = 0.02
    ob = bpy.data.objects.new(name, ld)
    ob.location = loc
    d = Vector(look_at) - Vector(loc)
    ob.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(ob)


area("Orange right", (14, -6, -4), (0, 2, 0), (3, 14), "#ff6a14", 9000)
area("Orange below", (-2, -4, -12), (0, 2, 0), (18, 2), "#ff8228", 6000)
area("Blue key", (-10, -16, 10), (0, 2, 0), (10, 8), "#a8d4ff", 5000)
area("Rim", (0, 16, 8), (0, 0, 0), (20, 3), "#6fb2ff", 4000)

# No sphere probe: one inside the tangle would see only the inside of a tube, and every surface
# would mirror that blue murk. The world probe gives the room; the screen trace, the tubes.

# ------------------------------------------------------------------ camera
cam_data = bpy.data.cameras.new("Camera")
cam_data.lens = 38
cam_data.dof.use_dof = True
cam_data.dof.aperture_fstop = 0.03   # the scene is metres wide and 24 m away: only this melts the rest into light
cam = bpy.data.objects.new("Camera", cam_data)
cam.location = (0.0, -24.0, 0.5)
cam.rotation_euler = (math.radians(90), 0, 0)
scene.collection.objects.link(cam)
scene.camera = cam
focus = bpy.data.objects.new("Focus", None)
focus.location = (0, 0.5, 0)
scene.collection.objects.link(focus)
cam_data.dof.focus_object = focus

# ------------------------------------------------------------------ post: bloom and a soft glow
# The soft look: highlights bloom, and a heavily blurred copy is added over the picture (an
# "Orton" glow) so the edges of the light melt; a light vignette keeps the corners calm.
def post():
    g = bpy.data.node_groups.new("Post", "CompositorNodeTree")
    g.interface.new_socket("Image", in_out="OUTPUT", socket_type="NodeSocketColor")
    n, l = g.nodes, g.links
    rl = n.new("CompositorNodeRLayers")
    bloom = n.new("CompositorNodeGlare")
    bloom.inputs["Type"].default_value = "Bloom"
    bloom.inputs["Quality"].default_value = "High"
    bloom.inputs["Threshold"].default_value = 0.6
    bloom.inputs["Strength"].default_value = 0.55
    bloom.inputs["Size"].default_value = 0.85
    bloom.inputs["Clamp"].default_value = True        # no coloured fireflies from one hot pixel
    bloom.inputs["Maximum"].default_value = 6.0
    speck = n.new("CompositorNodeDespeckle")   # the odd hot pixel from the screen-traced glass
    l.new(rl.outputs["Image"], speck.inputs["Image"])
    l.new(speck.outputs["Image"], bloom.inputs["Image"])
    blur = n.new("CompositorNodeBlur")
    r = max(2, int(W * 0.018))
    blur.inputs["Size"].default_value = (r, r)
    blur.inputs["Type"].default_value = "Gaussian"
    l.new(bloom.outputs["Image"], blur.inputs["Image"])
    glow = n.new("ShaderNodeMix")
    glow.data_type = "RGBA"
    # added, not screened: in linear light a highlight above 1 would screen to a negative (green) value
    glow.blend_type = "ADD"
    glow.inputs["Factor"].default_value = 0.3
    l.new(bloom.outputs["Image"], glow.inputs["A"])
    l.new(blur.outputs["Image"], glow.inputs["B"])
    mask = n.new("CompositorNodeEllipseMask")
    mask.inputs["Size"].default_value = (1.25, 1.35)
    vblur = n.new("CompositorNodeBlur")
    vr = max(2, int(W * 0.12))
    vblur.inputs["Size"].default_value = (vr, vr)
    l.new(mask.outputs["Mask"], vblur.inputs["Image"])
    vig = n.new("ShaderNodeMix")
    vig.data_type = "RGBA"
    vig.blend_type = "MULTIPLY"
    vig.inputs["Factor"].default_value = 0.45
    inv = n.new("ShaderNodeMix")   # 1 in the middle, dark at the corners: multiply by the mask
    l.new(glow.outputs["Result"], vig.inputs["A"])
    l.new(vblur.outputs["Image"], vig.inputs["B"])
    n.remove(inv)
    out = n.new("NodeGroupOutput")
    l.new(vig.outputs["Result"], out.inputs[0])
    scene.compositing_node_group = g
    scene.render.use_compositing = True


post()

if blend:
    bpy.ops.wm.save_as_mainfile(filepath=blend)
if not no_render:
    scene.render.filepath = out
    bpy.ops.render.render(write_still=True)
    print("WROTE", out)
