"""Renders the photo-real UI assets for Ruby 73 with Blender (bpy).

Usage: python3 tools/render/render_assets.py <out dir> [only=name,...] [samples=N]
Produces vertical film-strips for the knobs (one frame per position) and still images
for the panel, fader cap and buttons. Everything is procedural: no external textures.
"""
import bpy, bmesh, math, sys, os
from mathutils import Vector

OUT = sys.argv[1]
ARGS = dict(a.split("=", 1) for a in sys.argv[2:] if "=" in a)
ONLY = set(ARGS["only"].split(",")) if "only" in ARGS else None
SAMPLES = int(ARGS.get("samples", "48"))
os.makedirs(OUT, exist_ok=True)

KNOB_FILL = 0.80   # knob diameter as a fraction of the frame width (must match the plug-in)


# ---------------------------------------------------------------------------------------------
def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = SAMPLES
    sc.cycles.use_denoising = True
    sc.cycles.max_bounces = 6
    sc.render.film_transparent = True
    sc.view_settings.view_transform = "AgX"
    sc.view_settings.look = "AgX - Medium High Contrast"
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_mode = "RGBA"
    world = bpy.data.worlds.new("w"); sc.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs[0].default_value = (0.32, 0.33, 0.35, 1); bg.inputs[1].default_value = 0.55
    return sc


def material(name, color, metallic=0.0, rough=0.4, coat=0.0, emission=None, aniso=0.0, bump=None):
    m = bpy.data.materials.new(name); m.use_nodes = True
    nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*color, 1)
    p.inputs["Metallic"].default_value = metallic
    p.inputs["Roughness"].default_value = rough
    p.inputs["Coat Weight"].default_value = coat
    p.inputs["Coat Roughness"].default_value = 0.08
    if aniso:
        p.inputs["Anisotropic"].default_value = aniso
    if emission:
        p.inputs["Emission Color"].default_value = (*emission[0], 1)
        p.inputs["Emission Strength"].default_value = emission[1]
    if bump:  # (scale, strength, stretch_x) procedural noise bump (paint grain / brushed metal)
        tc = nt.nodes.new("ShaderNodeTexCoord"); mp = nt.nodes.new("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = (bump[2], 1, 1)
        nz = nt.nodes.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = bump[0]
        nz.inputs["Detail"].default_value = 12
        bm = nt.nodes.new("ShaderNodeBump"); bm.inputs["Strength"].default_value = bump[1]
        nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
        nt.links.new(mp.outputs["Vector"], nz.inputs["Vector"])
        nt.links.new(nz.outputs["Fac"], bm.inputs["Height"])
        nt.links.new(bm.outputs["Normal"], p.inputs["Normal"])
    return m


def link(obj):
    bpy.context.scene.collection.objects.link(obj)
    return obj


def mesh_obj(name, bm, mat=None, smooth=True, bevel=0.0, segs=3):
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    ob = link(bpy.data.objects.new(name, me))
    if mat: ob.data.materials.append(mat)
    if bevel:
        mod = ob.modifiers.new("bev", "BEVEL"); mod.width = bevel; mod.segments = segs
        mod.limit_method = "ANGLE"
    if smooth:
        bpy.context.view_layer.objects.active = ob; ob.select_set(True)
        bpy.ops.object.shade_smooth_by_angle(angle=math.radians(35))
        ob.select_set(False)
    return ob


def cylinder(name, r, h, z0=0.0, mat=None, verts=96, r_top=None, bevel=0.0):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=verts, radius1=r, radius2=r if r_top is None else r_top, depth=h)
    bmesh.ops.translate(bm, verts=bm.verts, vec=(0, 0, z0 + h / 2))
    return mesh_obj(name, bm, mat, bevel=bevel)


def ring(name, r_out, r_in, h, z0, mat, verts=128, bevel=0.0):
    bm = bmesh.new()
    a = bmesh.ops.create_circle(bm, cap_ends=False, segments=verts, radius=r_out)["verts"]
    b = bmesh.ops.create_circle(bm, cap_ends=False, segments=verts, radius=r_in)["verts"]
    # bridge outer and inner circles into a flat annulus, then extrude
    edges_a = [e for e in bm.edges if all(v in a for v in e.verts)]
    edges_b = [e for e in bm.edges if all(v in b for v in e.verts)]
    bmesh.ops.bridge_loops(bm, edges=edges_a + edges_b)
    faces = list(bm.faces)
    ext = bmesh.ops.extrude_face_region(bm, geom=faces)
    bmesh.ops.translate(bm, verts=[v for v in ext["geom"] if isinstance(v, bmesh.types.BMVert)], vec=(0, 0, h))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bmesh.ops.translate(bm, verts=bm.verts, vec=(0, 0, z0))
    return mesh_obj(name, bm, mat, bevel=bevel)


def knurl(name, r, h, z0, count, mat, depth=0.035, width=0.03):
    """Ridges around a cylinder: thin boxes placed radially."""
    bm = bmesh.new()
    for i in range(count):
        a = 2 * math.pi * i / count
        g = bmesh.ops.create_cube(bm, size=1.0)["verts"]
        bmesh.ops.scale(bm, verts=g, vec=(width, depth * 2, h))
        bmesh.ops.translate(bm, verts=g, vec=(0, r, z0 + h / 2))
        bmesh.ops.rotate(bm, verts=g, cent=(0, 0, 0), matrix=__import__("mathutils").Matrix.Rotation(a, 3, "Z"))
    return mesh_obj(name, bm, mat, smooth=False, bevel=0.008, segs=2)


def prism(name, pts, h, z0, mat, bevel=0.04):
    bm = bmesh.new()
    vs = [bm.verts.new((x, y, z0)) for x, y in pts]
    f = bm.faces.new(vs)
    ext = bmesh.ops.extrude_face_region(bm, geom=[f])
    bmesh.ops.translate(bm, verts=[v for v in ext["geom"] if isinstance(v, bmesh.types.BMVert)], vec=(0, 0, h))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return mesh_obj(name, bm, mat, bevel=bevel, segs=4)


def box(name, sx, sy, sz, loc, mat, bevel=0.0):
    bm = bmesh.new(); g = bmesh.ops.create_cube(bm, size=1.0)["verts"]
    bmesh.ops.scale(bm, verts=g, vec=(sx, sy, sz)); bmesh.ops.translate(bm, verts=g, vec=loc)
    return mesh_obj(name, bm, mat, smooth=False, bevel=bevel, segs=3)


def pointer_outline(body, tip, half_w=0.09, n=72):
    """2D outline of a 'chicken-head' pointer knob pointing to +Y."""
    pts = []
    a0 = math.radians(28)
    for i in range(n + 1):
        a = a0 + (2 * math.pi - 2 * a0) * i / n
        pts.append((body * math.sin(a), body * math.cos(a)))
    # taper up to the tip
    pts.append((-half_w, tip * 0.96))
    pts.append((0.0, tip))
    pts.append((half_w, tip * 0.96))
    return pts[::-1] if False else pts


def lights(scale=1.0):
    def area(name, loc, size, energy, color=(1, 1, 1), shadow=True):
        ld = bpy.data.lights.new(name, "AREA"); ld.size = size * scale; ld.energy = energy * scale * scale; ld.color = color
        ld.use_shadow = shadow
        ob = link(bpy.data.objects.new(name, ld)); ob.location = Vector(loc) * scale
        d = -ob.location; ob.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
    area("key", (-2.2, 2.6, 3.4), 2.2, 420)
    area("fill", (2.6, -1.0, 2.6), 3.0, 120, (0.9, 0.95, 1.0), shadow=False)
    area("rim", (0.0, 3.2, 0.9), 1.6, 160, shadow=False)


def camera(ortho, res):
    sc = bpy.context.scene
    cd = bpy.data.cameras.new("cam"); cd.type = "ORTHO"; cd.ortho_scale = ortho
    cam = link(bpy.data.objects.new("cam", cd)); cam.location = (0, 0, 10); cam.rotation_euler = (0, 0, 0)
    sc.camera = cam
    sc.render.resolution_x = res[0]; sc.render.resolution_y = res[1]; sc.render.resolution_percentage = 100
    return cam


def shadow_catcher(size=6):
    bm = bmesh.new(); bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=size)
    ob = mesh_obj("catcher", bm, smooth=False); ob.is_shadow_catcher = True
    return ob


def render_strip(name, parent, frames, span_deg, res):
    """Rotates 'parent' clockwise through span and stacks the frames vertically."""
    import numpy as np
    sc = bpy.context.scene
    tiles = []
    for i in range(frames):
        t = i / (frames - 1) if frames > 1 else 0.5
        ang = math.radians(-span_deg / 2 + span_deg * t)
        parent.rotation_euler = (0, 0, -ang)   # clockwise seen from above
        path = os.path.join(OUT, f"_tmp_{name}.png")
        sc.render.filepath = path
        bpy.ops.render.render(write_still=True)
        img = bpy.data.images.load(path)
        px = np.array(img.pixels[:], dtype=np.float32).reshape(res, res, 4)[::-1]
        # fade the caught shadow to zero before the frame edge (no visible square)
        yy, xx = np.mgrid[0:res, 0:res]
        d = np.hypot(xx - res / 2 + 0.5, yy - res / 2 + 0.5) / res
        fade = np.clip((0.5 - d) / (0.5 - KNOB_FILL / 2 - 0.005), 0, 1)
        px[..., 3] *= fade
        tiles.append(px); bpy.data.images.remove(img)
    strip = np.concatenate(tiles, axis=0)
    out = bpy.data.images.new(name, res, res * frames, alpha=True)
    out.pixels = strip[::-1].ravel()
    out.filepath_raw = os.path.join(OUT, f"{name}.png"); out.file_format = "PNG"
    out.save()
    os.remove(os.path.join(OUT, f"_tmp_{name}.png"))
    print("wrote", name, frames, "frames")


def empty_parent():
    e = link(bpy.data.objects.new("knob", None))
    return e


def parent_all(e, objs):
    for o in objs:
        o.parent = e


# ---------------------------------------------------------------------------------------------
# Knob builders. Knob radius = 1 (diameter 2). Pointer at +Y.

def mats():
    return dict(
        skirt=material("skirt", (0.025, 0.026, 0.028), metallic=0.9, rough=0.32),
        alu=material("alu", (0.80, 0.81, 0.82), metallic=1.0, rough=0.18, aniso=0.6),
        red=material("red", (0.12, 0.004, 0.006), rough=0.3, coat=1.0),
        navy=material("navy", (0.008, 0.02, 0.07), rough=0.28, coat=1.0),
        ivory=material("ivory", (0.30, 0.255, 0.16), rough=0.45, coat=0.25),
        white=material("white", (0.92, 0.92, 0.88), rough=0.4),
        black=material("black", (0.012, 0.012, 0.013), rough=0.35, coat=0.3),
    )


def knob_pointer(m, color_mat):
    """Dark knurled skirt with a pointer-shaped cap (gain / HPF)."""
    objs = [cylinder("skirt", 1.0, 0.22, 0.0, m["skirt"], bevel=0.03),
            knurl("kn", 1.0, 0.2, 0.0, 90, m["skirt"]),
            cylinder("skirtTop", 0.88, 0.06, 0.22, m["skirt"], r_top=0.80, bevel=0.01),
            box("skirtLine", 0.035, 0.22, 0.012, (0, 0.88, 0.285), m["white"])]
    objs.append(prism("pointer", pointer_outline(0.56, 0.94), 0.5, 0.28, color_mat, bevel=0.07))
    dome = cylinder("dome", 0.46, 0.12, 0.78, color_mat, r_top=0.30, bevel=0.06)
    objs.append(dome)
    objs.append(box("line", 0.045, 0.46, 0.02, (0, 0.62, 0.79), m["white"]))
    return objs


def knob_silver(m):
    objs = [cylinder("skirt", 1.0, 0.18, 0.0, m["skirt"], bevel=0.03),
            knurl("kn", 1.0, 0.16, 0.0, 64, m["skirt"]),
            box("skirtLine", 0.05, 0.2, 0.012, (0, 0.88, 0.19), m["white"]),
            cylinder("body", 0.74, 0.55, 0.18, m["skirt"], r_top=0.70, bevel=0.03),
            knurl("kn2", 0.72, 0.45, 0.22, 48, m["skirt"], depth=0.025, width=0.04),
            cylinder("cap", 0.66, 0.08, 0.73, m["alu"], r_top=0.62, bevel=0.03),
            box("capLine", 0.05, 0.36, 0.012, (0, 0.36, 0.815), m["white"])]
    return objs


def knob_ring(m):
    """Ivory outer ring of a concentric pair (inner hole for the small knob)."""
    objs = [ring("ring", 1.0, 0.58, 0.32, 0.0, m["ivory"], bevel=0.035),
            knurl("kn", 1.0, 0.28, 0.02, 72, m["ivory"], depth=0.03),
            box("tab", 0.07, 0.2, 0.012, (0, 0.82, 0.33), m["black"])]
    return objs


def render_knob(name, builder, frames, span, res):
    reset(); m = mats()
    camera(2.0 / KNOB_FILL, (res, res))
    lights()
    shadow_catcher()
    e = empty_parent()
    parent_all(e, builder(m))
    render_strip(name, e, frames, span, res)


# ---------------------------------------------------------------------------------------------
# Fader cap and buttons

def render_fader(res=(160, 160)):
    reset(); m = mats()
    camera(2.0, res); lights(); shadow_catcher()
    capm = material("fadercap", (0.004, 0.004, 0.005), rough=0.75)
    box("cap", 1.6, 1.6, 0.5, (0, 0, 0.25), capm, bevel=0.12)
    for i in range(9):
        y = -0.6 + i * 0.15
        box(f"rib{i}", 1.52, 0.045, 0.06, (0, y, 0.52), capm, bevel=0.015)
    box("line", 1.5, 0.05, 0.02, (0, 0, 0.56), m["white"])
    bpy.context.scene.render.filepath = os.path.join(OUT, "fader.png")
    bpy.ops.render.render(write_still=True); print("wrote fader")


def render_button(name, lit, res=(160, 80)):
    reset(); m = mats()
    camera(2.4, res); lights(); shadow_catcher()
    bezel = material("bezel", (0.01, 0.01, 0.012), rough=0.5)
    box("bezel", 2.3, 1.1, 0.12, (0, 0, 0.06), bezel, bevel=0.05)
    capm = material("cap", (0.80, 0.74, 0.58), rough=0.35, coat=0.6,
                    emission=((1.0, 0.62, 0.25), 0.9) if lit else None)
    box("cap", 2.1, 0.92, 0.26 if not lit else 0.18, (0, 0, 0.2 if not lit else 0.16), capm, bevel=0.08)
    bpy.context.scene.render.filepath = os.path.join(OUT, f"{name}.png")
    bpy.ops.render.render(write_still=True); print("wrote", name)


# ---------------------------------------------------------------------------------------------
# Panel background (460 x 940 base units, rendered at 2x)

def render_panel(scale=2):
    W, H = 460, 940
    reset()
    sc = bpy.context.scene; sc.render.film_transparent = False
    sc.cycles.samples = max(32, SAMPLES)
    cam = camera(W, (W * scale, H * scale)); cam.location = (W / 2, -H / 2, 50)
    sc.camera.data.ortho_scale = H
    sc.render.pixel_aspect_x = 1; sc.render.pixel_aspect_y = 1
    # lights scaled to panel size
    def area(name, loc, size, energy):
        ld = bpy.data.lights.new(name, "AREA"); ld.size = size; ld.energy = energy
        ob = link(bpy.data.objects.new(name, ld)); ob.location = loc
        d = Vector((W / 2, -H / 2, 0)) - ob.location; ob.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
    area("key", (-300, 400, 900), 900, 9.0e6)
    area("fill", (W + 400, -H - 200, 700), 1200, 3.0e6)

    paint = material("paint", (0.065, 0.088, 0.125), rough=0.55, bump=(900, 0.15, 1))
    brushed = material("brushed", (0.92, 0.93, 0.94), metallic=1.0, rough=0.33, bump=(60, 0.25, 0.02))
    # brushed streaks: stretched noise modulates colour and roughness
    bnt = brushed.node_tree; bp = bnt.nodes["Principled BSDF"]
    btc = bnt.nodes.new("ShaderNodeTexCoord"); bmp = bnt.nodes.new("ShaderNodeMapping")
    bmp.inputs["Scale"].default_value = (0.002, 0.12, 1)
    bnz = bnt.nodes.new("ShaderNodeTexNoise"); bnz.inputs["Scale"].default_value = 6.0; bnz.inputs["Detail"].default_value = 15
    bramp = bnt.nodes.new("ShaderNodeValToRGB")
    bramp.color_ramp.elements[0].color = (0.55, 0.56, 0.58, 1); bramp.color_ramp.elements[1].color = (0.95, 0.96, 0.97, 1)
    bnt.links.new(btc.outputs["Object"], bmp.inputs["Vector"]); bnt.links.new(bmp.outputs["Vector"], bnz.inputs["Vector"])
    bnt.links.new(bnz.outputs["Fac"], bramp.inputs["Fac"]); bnt.links.new(bramp.outputs["Color"], bp.inputs["Base Color"])
    wood = bpy.data.materials.new("wood"); wood.use_nodes = True
    nt = wood.node_tree; p = nt.nodes["Principled BSDF"]
    p.inputs["Roughness"].default_value = 0.45; p.inputs["Coat Weight"].default_value = 0.6
    tc = nt.nodes.new("ShaderNodeTexCoord"); mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (1, 0.04, 1)
    wv = nt.nodes.new("ShaderNodeTexWave"); wv.inputs["Scale"].default_value = 0.15
    wv.inputs["Distortion"].default_value = 6; wv.inputs["Detail"].default_value = 6
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].color = (0.30, 0.14, 0.05, 1); ramp.color_ramp.elements[1].color = (0.62, 0.36, 0.16, 1)
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"]); nt.links.new(mp.outputs["Vector"], wv.inputs["Vector"])
    nt.links.new(wv.outputs["Fac"], ramp.inputs["Fac"]); nt.links.new(ramp.outputs["Color"], p.inputs["Base Color"])
    dark = material("dark", (0.01, 0.011, 0.012), rough=0.6)
    screwm = material("screw", (0.75, 0.76, 0.78), metallic=1.0, rough=0.25)

    def rect(name, x, y, w, h, z, mat, bevel=1.5):
        return box(name, w, h, z, (x + w / 2, -(y + h / 2), z / 2), mat, bevel=bevel)

    rect("back", -20, -20, W + 40, H + 40, 0.5, dark, bevel=0)
    rect("woodL", 0, 0, 14, H, 6, wood, 1.0)
    rect("woodR", W - 14, 0, 14, H, 6, wood, 1.0)
    rect("woodT", 0, 0, W, 6, 6, wood, 1.0)
    rect("woodB", 0, H - 4, W, 4, 6, wood, 1.0)
    rect("header", 14, 6, W - 28, 40, 2, dark, 0)
    rect("module", 16, 48, 238, 888, 4, paint, 1.2)
    rect("stripTop", 256, 48, 188, 98, 4, brushed, 1.2)
    rect("stripMid", 256, 150, 188, 620, 4, brushed, 1.2)
    rect("stripBot", 256, 774, 188, 162, 4, brushed, 1.2)
    rect("faderSlot", 347, 186, 6, 528, 4.6, dark, 1.5)
    for (x, y) in ((34, 66), (236, 66), (34, 918), (236, 918), (350, 182), (350, 716)):
        s = cylinder(f"screw{x}{y}", 6.0, 2.0, 4.0, screwm, verts=48, bevel=0.8)
        s.location = (x, -y, 0)
        for a in (0.4, 0.4 + math.pi / 2):
            sl = box(f"slot{x}{y}{a}", 8.5, 1.6, 1.4, (0, 0, 0), dark)
            sl.rotation_euler = (0, 0, a)
            sl.location = (x, -y, 6.1)
    sc.render.filepath = os.path.join(OUT, "panel.png")
    bpy.ops.render.render(write_still=True); print("wrote panel")


JOBS = {
    "knob_gain":   lambda: render_knob("knob_gain", lambda m: knob_pointer(m, m["red"]), int(ARGS.get("frames", 20)), 300, 256),
    "knob_hpf":    lambda: render_knob("knob_hpf", lambda m: knob_pointer(m, m["navy"]), 61, 200, 176),
    "knob_silver": lambda: render_knob("knob_silver", knob_silver, 64, 280, 160),
    "knob_ring":   lambda: render_knob("knob_ring", knob_ring, 61, 240, 224),
    "fader": render_fader,
    "button_off": lambda: render_button("button_off", False),
    "button_on": lambda: render_button("button_on", True),
    "panel": render_panel,
}

for name, job in JOBS.items():
    if ONLY is None or name in ONLY:
        job()
