import bpy, math, sys, random
from mathutils import Vector

args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
SCENE = args[0] if args else 'books'
SAMPLES = int(args[1]) if len(args) > 1 else 64
RES = float(args[2]) if len(args) > 2 else 0.5
OUT = args[3] if len(args) > 3 else f'/tmp/mk/{SCENE}.png'
random.seed(4)

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.render.engine = 'CYCLES'
sc.cycles.device = 'CPU'
sc.cycles.samples = SAMPLES
sc.cycles.use_denoising = True
sc.cycles.denoiser = 'OPENIMAGEDENOISE'
sc.cycles.max_bounces = 6
sc.render.resolution_x = int(2400 * RES)
sc.render.resolution_y = int(1800 * RES)
sc.render.film_transparent = False
sc.view_settings.view_transform = 'AgX'
try:
    sc.view_settings.look = 'AgX - Medium High Contrast'
except Exception as e:
    print('look fail', e)
sc.view_settings.exposure = -0.3
print('LOOK', sc.view_settings.look)
sc.render.image_settings.file_format = 'PNG'
sc.render.filepath = OUT

# ---------------- helpers ----------------
def mat(name, color=(0.8, 0.8, 0.8), rough=0.5, metal=0.0, spec=0.5):
    m = bpy.data.materials.new(name); m.use_nodes = True
    b = m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (*color, 1)
    b.inputs['Roughness'].default_value = rough
    b.inputs['Metallic'].default_value = metal
    b.inputs['Specular IOR Level'].default_value = spec
    return m

def nodes(m):
    return m.node_tree.nodes, m.node_tree.links, m.node_tree.nodes['Principled BSDF']

def srgb(r, g, b):
    f = lambda c: (c / 255) ** 2.2
    return (f(r), f(g), f(b))

def box(name, size, loc, m=None, bevel=0.0008, parent=None, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot)
    o = bpy.context.object; o.name = name
    o.scale = size
    bpy.ops.object.transform_apply(scale=True)
    if bevel:
        bm = o.modifiers.new('bev', 'BEVEL'); bm.width = bevel; bm.segments = 3
    if m: o.data.materials.append(m)
    if parent: o.parent = parent
    return o

def cyl(name, r, d, loc, m=None, rot=(0, 0, 0), parent=None, verts=48, bevel=0.0):
    bpy.ops.mesh.primitive_cylinder_add(radius=r, depth=d, location=loc, rotation=rot, vertices=verts)
    o = bpy.context.object; o.name = name
    if bevel:
        bm = o.modifiers.new('bev', 'BEVEL'); bm.width = bevel; bm.segments = 3
    bpy.ops.object.shade_smooth()
    if m: o.data.materials.append(m)
    if parent: o.parent = parent
    return o

def bump(m, scale=200, strength=0.08, detail=8):
    n, l, b = nodes(m)
    t = n.new('ShaderNodeTexNoise'); t.inputs['Scale'].default_value = scale; t.inputs['Detail'].default_value = detail
    bp = n.new('ShaderNodeBump'); bp.inputs['Strength'].default_value = strength
    l.new(t.outputs['Fac'], bp.inputs['Height']); l.new(bp.outputs['Normal'], b.inputs['Normal'])
    return m

def wood(name, c1, c2, scale=6, rough=0.45, axis='X', distort=6, ring=True):
    # long streaky grain along X (or Y), with soft figure
    m = mat(name, rough=rough)
    n, l, b = nodes(m)
    tc = n.new('ShaderNodeTexCoord')
    mp = n.new('ShaderNodeMapping')
    if axis == 'Y': mp.inputs['Rotation'].default_value = (0, 0, math.pi / 2)
    mp.inputs['Scale'].default_value = (0.08, 3.0, 3.0)
    l.new(tc.outputs['Object'], mp.inputs['Vector'])
    w = n.new('ShaderNodeTexWave'); w.wave_type = 'BANDS'; w.bands_direction = 'Y'
    w.inputs['Scale'].default_value = scale; w.inputs['Distortion'].default_value = 14
    w.inputs['Detail'].default_value = 6; w.inputs['Detail Scale'].default_value = 0.8
    l.new(mp.outputs['Vector'], w.inputs['Vector'])
    mp2 = n.new('ShaderNodeMapping'); mp2.inputs['Scale'].default_value = (4, 200, 200)
    if axis == 'Y': mp2.inputs['Rotation'].default_value = (0, 0, math.pi / 2)
    l.new(tc.outputs['Object'], mp2.inputs['Vector'])
    nz = n.new('ShaderNodeTexNoise'); nz.inputs['Scale'].default_value = 1; nz.inputs['Detail'].default_value = 8
    l.new(mp2.outputs['Vector'], nz.inputs['Vector'])
    nz2 = n.new('ShaderNodeTexNoise'); nz2.inputs['Scale'].default_value = 3; nz2.inputs['Detail'].default_value = 3
    l.new(tc.outputs['Object'], nz2.inputs['Vector'])
    a = n.new('ShaderNodeMath'); a.operation = 'MULTIPLY_ADD'; a.inputs[1].default_value = 0.35
    l.new(w.outputs['Fac'], a.inputs[0]); l.new(nz.outputs['Fac'], a.inputs[2])
    a2 = n.new('ShaderNodeMath'); a2.operation = 'MULTIPLY_ADD'; a2.inputs[1].default_value = 0.4
    l.new(nz2.outputs['Fac'], a2.inputs[0]); l.new(a.outputs[0], a2.inputs[2])
    a3 = n.new('ShaderNodeMath'); a3.operation = 'SUBTRACT'; a3.inputs[1].default_value = 0.35
    l.new(a2.outputs[0], a3.inputs[0])
    cr = n.new('ShaderNodeValToRGB')
    cr.color_ramp.elements[0].color = (*c1, 1); cr.color_ramp.elements[1].color = (*c2, 1)
    cr.color_ramp.elements[1].position = 0.75
    l.new(a3.outputs[0], cr.inputs['Fac']); l.new(cr.outputs['Color'], b.inputs['Base Color'])
    bp = n.new('ShaderNodeBump'); bp.inputs['Strength'].default_value = 0.03
    l.new(nz.outputs['Fac'], bp.inputs['Height']); l.new(bp.outputs['Normal'], b.inputs['Normal'])
    return m

def ply_edge(name):
    # laminations stacked along object Y (depth)
    m = mat(name, rough=0.6)
    n, l, b = nodes(m)
    tc = n.new('ShaderNodeTexCoord')
    sep = n.new('ShaderNodeSeparateXYZ'); l.new(tc.outputs['Object'], sep.inputs[0])
    mth = n.new('ShaderNodeMath'); mth.operation = 'MULTIPLY'; mth.inputs[1].default_value = 1000 / 1.5  # 1.5mm plies
    l.new(sep.outputs['Y'], mth.inputs[0])
    fr = n.new('ShaderNodeMath'); fr.operation = 'FRACT'; l.new(mth.outputs[0], fr.inputs[0])
    cr = n.new('ShaderNodeValToRGB')
    cr.color_ramp.interpolation = 'EASE'
    e = cr.color_ramp.elements
    e[0].position = 0.0; e[0].color = (*srgb(150, 120, 82), 1)
    e[1].position = 0.18; e[1].color = (*srgb(226, 200, 158), 1)
    e3 = e.new(0.85); e3.color = (*srgb(218, 190, 148), 1)
    l.new(fr.outputs[0], cr.inputs['Fac'])
    nz = n.new('ShaderNodeTexNoise'); nz.inputs['Scale'].default_value = 300
    mx = n.new('ShaderNodeMix'); mx.data_type = 'RGBA'; mx.blend_type = 'MULTIPLY'; mx.inputs['Factor'].default_value = 0.15
    l.new(cr.outputs['Color'], mx.inputs[6]); l.new(nz.outputs['Color'], mx.inputs[7])
    l.new(mx.outputs[2], b.inputs['Base Color'])
    return m

# ---------------- product ----------------
def product(tex):
    root = bpy.data.objects.new('NowPlaying', None); bpy.context.collection.objects.link(root)
    # panel front: image on a plane, panel body thin box
    pm = mat('panel_face', rough=0.5, spec=0.18)
    n, l, b = nodes(pm)
    it = n.new('ShaderNodeTexImage'); it.image = bpy.data.images.load(tex); it.interpolation = 'Cubic'
    l.new(it.outputs['Color'], b.inputs['Base Color'])
    # faint micro texture so it reads as a matte film, not a screen
    nz = n.new('ShaderNodeTexNoise'); nz.inputs['Scale'].default_value = 3000
    bp = n.new('ShaderNodeBump'); bp.inputs['Strength'].default_value = 0.03
    l.new(nz.outputs['Fac'], bp.inputs['Height']); l.new(bp.outputs['Normal'], b.inputs['Normal'])
    W, H, T = 0.209, 0.285, 0.0012
    bpy.ops.mesh.primitive_plane_add(size=1, location=(0, -0.00001, H / 2), rotation=(math.pi / 2, 0, 0))
    face = bpy.context.object; face.scale = (W, H, 1); bpy.ops.object.transform_apply(scale=True)
    face.data.materials.append(pm); face.parent = root
    edge = mat('panel_edge', srgb(120, 124, 126), rough=0.3, spec=0.6)
    box('panel', (W, T, H), (0, T / 2, H / 2), edge, bevel=0.0002, parent=root)
    birch = ply_edge('ply')
    fs = box('front_skin', (0.203, 0.003, 0.279), (0, T + 0.0015, H / 2), birch, 0.0004, root)
    core = box('core', (0.189, 0.018, 0.265), (0, T + 0.003 + 0.009, H / 2), birch, 0.0006, root)
    bs = box('back_skin', (0.189, 0.003, 0.265), (0, T + 0.021 + 0.0015, H / 2), birch, 0.0006, root)
    # brass screws on back
    brass = mat('brass', srgb(200, 160, 90), rough=0.3, metal=1)
    for sx in (-0.08, 0.08):
        for sz in (0.03, 0.255):
            cyl('screw', 0.003, 0.001, (sx, 0.0255, sz), brass, rot=(math.pi / 2, 0, 0), parent=root)
    # controls on right edge, x = +0.0945
    chrome = mat('chrome', (0.9, 0.9, 0.9), rough=0.08, metal=1)
    ex = 0.0945; yc = T + 0.003 + 0.009
    # ON/OFF: Arcolectric (Bulgin) 8600-series curved rocker, H8600VBAAS. Bezel 21 x 15 mm, rebated
    # into the edge so ~1.5 mm stands proud; rocker crown ~4 mm at the ON end, flush at the OFF end.
    bez = mat('rocker_bezel', srgb(26, 25, 24), rough=0.55, spec=0.35)
    rkm = mat('rocker', srgb(20, 19, 18), rough=0.42, spec=0.45)
    wht = mat('legend', srgb(232, 228, 218), rough=0.6)
    box('rocker_bezel', (0.003, 0.015, 0.021), (ex, yc, 0.205), bez, bevel=0.0007, parent=root)
    rk = box('rocker', (0.006, 0.011, 0.018), (ex - 0.0005, yc, 0.205), rkm, bevel=0.0016, parent=root,
             rot=(0, math.radians(9), 0))
    for mod in rk.modifiers:
        if mod.type == 'BEVEL': mod.segments = 6
    box('rocker_I', (0.0004, 0.0012, 0.0045), (ex + 0.0034, yc, 0.2095), wht, bevel=0.0001, parent=root,
        rot=(0, math.radians(9), 0))
    red = mat('cap_red', srgb(170, 40, 34), rough=0.35)
    blk = mat('cap_blk', srgb(30, 30, 30), rough=0.4)
    for z, cm in ((0.168, red), (0.138, blk)):
        cyl('btn_bezel', 0.0062, 0.002, (ex + 0.001, yc, z), chrome, rot=(0, math.pi / 2, 0), parent=root)
        cyl('btn_cap', 0.0045, 0.003, (ex + 0.0025, yc, z), cm, rot=(0, math.pi / 2, 0), parent=root, bevel=0.0008)
    # usb-c port
    dark = mat('port', (0.01, 0.01, 0.01), rough=0.6)
    box('usbc', (0.0006, 0.0034, 0.0092), (ex + 0.0001, yc, 0.06), dark, bevel=0.0012, parent=root)
    return root

# ---------------- environment ----------------
def world(strength=0.6, color=(0.92, 0.9, 0.86)):
    w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True
    bg = w.node_tree.nodes['Background']
    bg.inputs['Color'].default_value = (*color, 1); bg.inputs['Strength'].default_value = strength

def area(loc, rot, size, energy, color=(1, 0.95, 0.88), shape='RECTANGLE', sy=None):
    bpy.ops.object.light_add(type='AREA', location=loc, rotation=rot)
    L = bpy.context.object; L.data.energy = energy; L.data.color = color
    L.data.shape = shape; L.data.size = size; L.data.size_y = sy or size
    return L

def sun(rot, energy, color=(1, 0.9, 0.78), angle=1.5):
    bpy.ops.object.light_add(type='SUN', rotation=rot)
    L = bpy.context.object; L.data.energy = energy; L.data.color = color; L.data.angle = math.radians(angle)
    return L

def camera(loc, target, lens=50, fstop=4.0, focus=None):
    bpy.ops.object.camera_add(location=loc)
    c = bpy.context.object; sc.camera = c
    d = Vector(target) - Vector(loc)
    c.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
    c.data.lens = lens
    c.data.dof.use_dof = True; c.data.dof.aperture_fstop = fstop
    c.data.dof.focus_distance = focus or d.length
    return c

def plaster(name, col):
    m = mat(name, col, rough=0.9, spec=0.3)
    n, l, b = nodes(m)
    t = n.new('ShaderNodeTexNoise'); t.inputs['Scale'].default_value = 4; t.inputs['Detail'].default_value = 10
    cr = n.new('ShaderNodeValToRGB')
    cr.color_ramp.elements[0].color = (*[c * 0.93 for c in col], 1); cr.color_ramp.elements[1].color = (*[min(1, c * 1.04) for c in col], 1)
    l.new(t.outputs['Fac'], cr.inputs['Fac']); l.new(cr.outputs['Color'], b.inputs['Base Color'])
    return bump(m, 400, 0.06)

def window_blinds(x0, x1, z0, z1, y, n=7, axis='x'):
    """Shadow-casting window mullions in front of an area light (outside the room)."""
    m = mat('mull', (0.05, 0.05, 0.05))
    for i in range(n + 1):
        t = i / n
        if axis == 'x':
            box('mull', (0.03, 0.03, z1 - z0), (x0 + (x1 - x0) * t, y, (z0 + z1) / 2), m, 0)
    box('mullh', (x1 - x0, 0.03, 0.03), ((x0 + x1) / 2, y, (z0 + z1) / 2), m, 0)

def book(loc, size, col, rot_z=0, page=srgb(236, 228, 210)):
    """book lying flat: size=(w,d,h) h=thickness. Cloth cover + page block."""
    w, d, h = size
    cm = mat('cloth', col, rough=0.75, spec=0.3); bump(cm, 900, 0.05, 4)
    pm = mat('pages', page, rough=0.8)
    n, l, b = nodes(pm)
    tc = n.new('ShaderNodeTexCoord'); sep = n.new('ShaderNodeSeparateXYZ'); l.new(tc.outputs['Object'], sep.inputs[0])
    mth = n.new('ShaderNodeMath'); mth.operation = 'SINE'
    mm = n.new('ShaderNodeMath'); mm.operation = 'MULTIPLY'; mm.inputs[1].default_value = 9000
    l.new(sep.outputs['Z'], mm.inputs[0]); l.new(mm.outputs[0], mth.inputs[0])
    bp = n.new('ShaderNodeBump'); bp.inputs['Strength'].default_value = 0.15
    l.new(mth.outputs[0], bp.inputs['Height']); l.new(bp.outputs['Normal'], b.inputs['Normal'])
    root = bpy.data.objects.new('book', None); bpy.context.collection.objects.link(root)
    root.location = loc; root.rotation_euler = (0, 0, rot_z)
    c = 0.0025
    box('cov_b', (w, d, c), (0, 0, c / 2), cm, 0.0006, root)
    box('cov_t', (w, d, c), (0, 0, h - c / 2), cm, 0.0006, root)
    box('spine', (c, d, h), (-w / 2 + c / 2, 0, h / 2), cm, 0.0009, root)
    box('pages', (w - c - 0.003, d - 0.006, h - 2 * c), (c / 2 - 0.0015 + 0.0, 0, h / 2), pm, 0.0003, root)
    return root

# ---------------- scenes ----------------
def scene_books():
    world(0.06, (0.85, 0.88, 0.95))
    wall = plaster('wall', srgb(226, 220, 208))
    box('wall', (6, 0.1, 4), (0, 0.45, 2), wall, 0)
    # oak sideboard top
    oak = wood('oak', srgb(150, 108, 66), srgb(196, 150, 100), scale=3)
    box('sideboard', (2.2, 0.48, 0.03), (0.2, 0.19, -0.015), oak, 0.002)
    front = mat('sb_front', srgb(52, 46, 40), rough=0.55)
    box('sb_body', (2.18, 0.46, 0.75), (0.2, 0.2, -0.405), front, 0.002)
    for gx in (-0.33, 0.2, 0.73):
        box('gap', (0.004, 0.005, 0.7), (gx, -0.031, -0.4), mat('g', (0.01, 0.01, 0.01)), 0)
    # book pile behind the product
    cols = [srgb(40, 52, 74), srgb(196, 186, 162), srgb(140, 52, 40), srgb(60, 70, 58), srgb(214, 160, 60), srgb(30, 30, 32), srgb(170, 150, 130)]
    z = 0.0
    th = [0.034, 0.028, 0.042, 0.022, 0.036, 0.026, 0.03]
    sizes = [(0.30, 0.24), (0.27, 0.22), (0.32, 0.25), (0.24, 0.19), (0.28, 0.23), (0.25, 0.2), (0.22, 0.17)]
    for i in range(6):
        w, d = sizes[i]
        book((0.01 + random.uniform(-0.015, 0.015), 0.085 + d / 2 + random.uniform(0, 0.01), z), (w, d, th[i]), cols[i], rot_z=math.radians(random.uniform(-4, 4)))
        z += th[i]
    top = z
    # product leaning on the pile: find lean so back-skin contacts top-front edge at y~0.088
    lean = math.radians(16)
    p = product('/tmp/mk/tex_ziggy.png')
    p.rotation_euler = (-lean, 0, 0)
    p.location = (0, -0.005, 0)
    # vase + small things
    clay = mat('clay', srgb(196, 182, 160), rough=0.85); bump(clay, 300, 0.1)
    bpy.ops.mesh.primitive_uv_sphere_add(radius=0.07, location=(0.42, 0.2, 0.07), segments=64, ring_count=32)
    v = bpy.context.object; v.scale = (1, 1, 1.25); bpy.ops.object.shade_smooth(); v.data.materials.append(clay)
    cyl('neck', 0.022, 0.08, (0.42, 0.2, 0.18), clay)
    stem = mat('stem', srgb(90, 80, 50), rough=0.7)
    for a in range(5):
        ang = math.radians(-20 + a * 10)
        bpy.ops.mesh.primitive_cylinder_add(radius=0.0016, depth=0.42, location=(0.42 + math.sin(ang) * 0.1, 0.2, 0.2 + 0.2), rotation=(0, ang, 0))
        o = bpy.context.object; o.data.materials.append(stem)
    # record leaning against the wall at left (an LP sleeve edge)
    sl = mat('sleeve', srgb(214, 204, 186), rough=0.8)
    box('lp', (0.314, 0.004, 0.314), (-0.45, 0.37, 0.155), sl, 0.001, rot=(math.radians(-10), 0, math.radians(3)))
    cup = mat('cup', srgb(120, 64, 44), rough=0.4); bump(cup, 400, 0.05)
    cyl('cup', 0.035, 0.07, (-0.26, 0.05, 0.035), cup, bevel=0.003)
    # light: window off to left
    area((-2.2, -0.6, 1.6), (0, math.radians(-70), math.radians(-15)), 1.6, 250, (1, 0.94, 0.85))
    area((1.5, -2.0, 1.2), (math.radians(70), 0, math.radians(35)), 2.5, 40, (0.85, 0.9, 1.0))
    sun((math.radians(58), 0, math.radians(-55)), 5.0, angle=2.5)
    camera((0.42, -0.78, 0.3), (0.03, 0.03, 0.135), lens=55, fstop=3.2)

def scene_coffee():
    world(0.06, (0.9, 0.9, 0.92))
    floor = wood('floor', srgb(120, 86, 56), srgb(170, 128, 86), scale=2.0, axis='Y')
    box('floor', (8, 8, 0.02), (0, 0, -0.01), floor, 0)
    rugm = mat('rug', srgb(214, 206, 190), rough=1.0); bump(rugm, 600, 0.3, 3)
    box('rug', (2.6, 1.9, 0.008), (0, 0.3, 0.004), rugm, 0.003)
    trav = mat('travertine', srgb(222, 208, 186), rough=0.55, spec=0.4)
    n, l, b = nodes(trav)
    tc = n.new('ShaderNodeTexCoord')
    wv = n.new('ShaderNodeTexWave'); wv.inputs['Scale'].default_value = 3; wv.inputs['Distortion'].default_value = 10; wv.inputs['Detail'].default_value = 6
    l.new(tc.outputs['Object'], wv.inputs['Vector'])
    nz = n.new('ShaderNodeTexNoise'); nz.inputs['Scale'].default_value = 120; nz.inputs['Detail'].default_value = 3
    l.new(tc.outputs['Object'], nz.inputs['Vector'])
    cr = n.new('ShaderNodeValToRGB'); cr.color_ramp.elements[0].color = (*srgb(200, 182, 156), 1); cr.color_ramp.elements[1].color = (*srgb(218, 204, 182), 1)
    l.new(wv.outputs['Fac'], cr.inputs['Fac'])
    pores = n.new('ShaderNodeValToRGB'); pores.color_ramp.elements[0].position = 0.28; pores.color_ramp.elements[0].color = (0.35, 0.35, 0.35, 1); pores.color_ramp.elements[1].position = 0.32
    l.new(nz.outputs['Fac'], pores.inputs['Fac'])
    mx = n.new('ShaderNodeMix'); mx.data_type = 'RGBA'; mx.blend_type = 'MULTIPLY'; mx.inputs['Factor'].default_value = 1
    l.new(cr.outputs['Color'], mx.inputs[6]); l.new(pores.outputs['Color'], mx.inputs[7]); l.new(mx.outputs[2], b.inputs['Base Color'])
    bp = n.new('ShaderNodeBump'); bp.inputs['Strength'].default_value = 0.2; l.new(pores.outputs['Color'], bp.inputs['Height']); l.new(bp.outputs['Normal'], b.inputs['Normal'])
    walnut = wood('walnut', srgb(52, 34, 22), srgb(98, 66, 42), scale=2.5)
    box('table_top', (1.1, 0.62, 0.04), (0, 0.3, 0.36), walnut, 0.004)
    box('table_base', (0.7, 0.3, 0.34), (0, 0.3, 0.17), trav, 0.003)
    T = 0.38
    p = product('/tmp/mk/tex_roses.png')
    p.rotation_euler = (math.radians(-90), 0, math.radians(-18))
    p.location = (-0.14, 0.13, T + 0.0256)
    # mug
    cer = mat('ceramic', srgb(52, 60, 70), rough=0.35); bump(cer, 500, 0.05)
    cyl('mug', 0.042, 0.095, (0.26, 0.22, T + 0.0475), cer, bevel=0.002)
    cof = mat('coffee', srgb(40, 24, 14), rough=0.1)
    cyl('coffee', 0.038, 0.001, (0.26, 0.22, T + 0.088), cof)
    bpy.ops.mesh.primitive_torus_add(major_radius=0.026, minor_radius=0.007, location=(0.30, 0.22, T + 0.05), rotation=(math.pi / 2, 0, 0))
    h = bpy.context.object; h.data.materials.append(cer); bpy.ops.object.shade_smooth()
    # books on table
    book((0.30, 0.45, T), (0.24, 0.30, 0.03), srgb(206, 196, 176), rot_z=math.radians(8))
    book((0.31, 0.44, T + 0.03), (0.19, 0.25, 0.022), srgb(150, 60, 44), rot_z=math.radians(2))
    # sofa behind
    boucle = mat('boucle', srgb(200, 192, 176), rough=1.0); bump(boucle, 250, 0.6, 3)
    box('sofa_seat', (2.3, 0.9, 0.42), (0, 1.25, 0.21), boucle, 0.05)
    box('sofa_back', (2.3, 0.25, 0.4), (0, 1.6, 0.6), boucle, 0.07)
    box('sofa_arm', (0.25, 0.9, 0.22), (-1.05, 1.25, 0.53), boucle, 0.07)
    box('cushion', (0.45, 0.14, 0.42), (0.6, 1.42, 0.62), mat('cush', srgb(150, 110, 60), rough=1.0), 0.06, rot=(math.radians(-10), 0, math.radians(8)))
    wall = plaster('wall', srgb(220, 214, 204))
    box('wall', (8, 0.1, 4), (0, 2.1, 2), wall, 0)
    # light: big window right
    area((2.4, 0.4, 1.4), (0, math.radians(75), math.radians(10)), 2.0, 350, (1, 0.95, 0.88))
    sun((math.radians(52), 0, math.radians(70)), 4.5, angle=2.5)
    area((-1.5, -1.5, 2.2), (math.radians(45), 0, math.radians(-40)), 2.5, 50, (0.85, 0.9, 1.0))
    camera((0.08, -0.3, 0.74), (-0.08, 0.3, 0.38), lens=40, fstop=2.8, focus=0.72)

def scene_kitchen():
    world(0.06, (0.9, 0.92, 0.96))
    wall = plaster('wall', srgb(232, 228, 220))
    box('wall', (6, 0.1, 3), (0, 0.05, 1.5), wall, 0)
    oak = wood('oak', srgb(160, 116, 72), srgb(204, 160, 110), scale=3)
    box('worktop', (3.2, 0.62, 0.035), (0, -0.31, 0.9), oak, 0.002)
    cab = mat('cab', srgb(64, 74, 64), rough=0.6)
    box('cabinets', (3.2, 0.58, 0.86), (0, -0.28, 0.44), cab, 0.002)
    for gx in (-0.6, 0.0, 0.6):
        box('gap', (0.004, 0.005, 0.8), (gx, -0.571, 0.45), mat('g', (0.01, 0.01, 0.01)), 0)
    box('handle', (2.6, 0.02, 0.012), (0, -0.58, 0.84), mat('brass2', srgb(190, 150, 80), rough=0.3, metal=1), 0.002)
    floor = mat('floor', srgb(180, 172, 160), rough=0.7)
    box('floor', (8, 8, 0.02), (0, -2, -0.01), floor, 0)
    # product hung on wall, front facing -y
    p = product('/tmp/mk/tex_currents.png')
    p.rotation_euler = (0, 0, 0)
    p.location = (0.05, -0.0285, 1.15)
    # floating shelf? keep it minimal: chopping board leaning, jug, lemons
    board = wood('board', srgb(130, 90, 55), srgb(180, 130, 80), scale=5)
    box('board', (0.3, 0.02, 0.44), (-0.45, -0.06, 0.92 + 0.22), board, 0.006, rot=(math.radians(-8), 0, 0))
    jug = mat('jug', srgb(236, 232, 222), rough=0.3); bump(jug, 200, 0.05)
    cyl('jug', 0.06, 0.2, (-0.2, -0.18, 0.92 + 0.1), jug, bevel=0.004)
    bowl = mat('bowl', srgb(120, 80, 60), rough=0.5)
    cyl('bowl', 0.12, 0.06, (0.45, -0.25, 0.9175 + 0.03), bowl, bevel=0.01)
    lemon = mat('lemon', srgb(222, 188, 40), rough=0.45); bump(lemon, 600, 0.2)
    for (lx, ly) in ((0.42, -0.26), (0.5, -0.22), (0.46, -0.31)):
        bpy.ops.mesh.primitive_uv_sphere_add(radius=0.03, location=(lx, ly, 0.9175 + 0.085))
        o = bpy.context.object; o.scale = (1.2, 1, 0.95); o.rotation_euler=(0,0,random.random()*3); bpy.ops.object.shade_smooth(); o.data.materials.append(lemon)
    # pendant light
    blk = mat('pend', srgb(30, 30, 30), rough=0.4)
    cyl('cord', 0.002, 0.9, (0.75, -0.45, 2.15), blk)
    bpy.ops.mesh.primitive_cone_add(radius1=0.14, radius2=0.03, depth=0.16, location=(0.75, -0.45, 1.66), vertices=64)
    o = bpy.context.object; o.data.materials.append(blk); bpy.ops.object.shade_smooth()
    # light: window to the left, raking across wall
    area((-2.5, -1.0, 1.7), (0, math.radians(-80), math.radians(-25)), 1.8, 350, (1, 0.94, 0.85))
    sun((math.radians(50), 0, math.radians(-62)), 5.0, angle=2.0)
    area((0.5, -3.0, 1.6), (math.radians(80), 0, 0), 3.0, 60, (0.88, 0.92, 1.0))
    camera((0.45, -1.95, 1.5), (0.02, -0.1, 1.08), lens=50, fstop=4.0, focus=1.95)

{'books': scene_books, 'coffee': scene_coffee, 'kitchen': scene_kitchen}[SCENE]()
bpy.ops.render.render(write_still=True)
print('DONE', OUT)
