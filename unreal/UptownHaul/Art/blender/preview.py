"""Renders moments of the real game world with Cycles, to judge models and layout without Unreal.
   g++ -std=c++17 -O2 -ISource/UptownHaul Tests/dump_world.cpp -o dump_world && ./dump_world DUMP
   python Art/blender/preview.py DUMP OUT.png SHOT [samples] [width height]       SHOT = drive bridge float gap town
Uses the same colours and scans as Content/Python/uptown_setup.py."""
import ast
import math
import os
import random
import sys

import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, '..', '..')
DUMP, OUT, SHOT = sys.argv[1:4]
SAMPLES = int(sys.argv[4]) if len(sys.argv) > 4 else 40
W, H = (int(sys.argv[5]), int(sys.argv[6])) if len(sys.argv) > 6 else (540, 960)

tree = ast.parse(open(os.path.join(ROOT, 'Content/Python/uptown_setup.py')).read())
TABLES = {n.targets[0].id: ast.literal_eval(n.value) for n in tree.body if isinstance(n, ast.Assign) and getattr(n.targets[0], 'id', '') in ('SURFACES', 'LEAVES')}
import json
AVERAGE = json.load(open(os.path.join(ROOT, 'Art/textures/averages.json')))
FOG, HAZE = .0008, (.62, .72, .76)

bpy.ops.wm.open_mainfile(filepath=os.path.join(HERE, 'uptown_assets.blend'))
scene = bpy.context.scene
for o in list(bpy.data.objects):
    if not o.name.startswith('SM_'):
        bpy.data.objects.remove(o)
MESH = {o.name[3:]: o.data for o in bpy.data.objects}
for o in list(bpy.data.objects):
    bpy.data.objects.remove(o)


# ------------------------------------------------------------------------------------------- materials
def material(name, colour=None, slug=None, metres=1, rough=.6, metal=0, vertex=False, slug2=None, metres2=1, leaf=False, emit=None, tint=1):
    m = bpy.data.materials.get('M_' + name) or bpy.data.materials.new('M_' + name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    N, L = nt.nodes.new, nt.links.new

    def math_(op, a, b=None, clamp=False):
        n = N('ShaderNodeMath'); n.operation = op; n.use_clamp = clamp
        for i, v in enumerate((a, b)):
            if v is None: continue
            if isinstance(v, (int, float)): n.inputs[i].default_value = v
            else: L(v, n.inputs[i])
        return n.outputs[0]

    def image(s, kind, size):
        uv, mp, t = N('ShaderNodeUVMap'), N('ShaderNodeMapping'), N('ShaderNodeTexImage')
        mp.inputs['Scale'].default_value = (1 / size,) * 3
        t.image = bpy.data.images.load(os.path.join(ROOT, 'Art/textures', f'{s}_{kind}.jpg'), check_existing=True)
        t.image.colorspace_settings.name = 'sRGB' if kind == 'diff' else 'Non-Color'
        L(uv.outputs[0], mp.inputs[0]); L(mp.outputs[0], t.inputs[0])
        return t.outputs[0]

    def grey(s, size):
        b = N('ShaderNodeRGBToBW'); L(image(s, 'diff', size), b.inputs[0])
        return math_('MAXIMUM', math_('MINIMUM', math_('DIVIDE', b.outputs[0], AVERAGE[s]), 2.2), .25)

    out = N('ShaderNodeOutputMaterial')
    if emit:
        e = N('ShaderNodeEmission'); e.inputs[0].default_value = (*emit, 1); L(e.outputs[0], out.inputs[0]); return m
    p = N('ShaderNodeBsdfPrincipled')
    p.inputs['Roughness'].default_value = rough; p.inputs['Metallic'].default_value = metal
    noise = N('ShaderNodeTexNoise'); geo = N('ShaderNodeNewGeometry'); L(geo.outputs['Position'], noise.inputs['Vector']); noise.inputs['Scale'].default_value = .16; noise.inputs['Detail'].default_value = 5
    shade = math_('ADD', math_('MULTIPLY', noise.outputs[0], .55 * tint), .72 * tint)
    if leaf:
        ob = N('ShaderNodeObjectInfo'); shade = math_('MULTIPLY', shade, math_('ADD', math_('MULTIPLY', ob.outputs['Random'], .6), .7))
    alpha = None
    if vertex:
        vc = N('ShaderNodeVertexColor'); vc.layer_name = 'Col'; base, alpha = vc.outputs[0], vc.outputs[1]
    else:
        rgb = N('ShaderNodeRGB'); rgb.outputs[0].default_value = (*colour, 1); base = rgb.outputs[0]
    if slug:
        g, nor = grey(slug, metres), image(slug, 'nor', metres)
        if slug2:
            mx = N('ShaderNodeMix'); L(alpha, mx.inputs[0]); L(g, mx.inputs[2]); L(grey(slug2, metres2), mx.inputs[3]); g = mx.outputs[0]
        shade = math_('MULTIPLY', shade, g)
        nm = N('ShaderNodeNormalMap'); L(nor, nm.inputs['Color']); nm.inputs[0].default_value = .8; L(nm.outputs[0], p.inputs['Normal'])
        if name in TABLES['SURFACES']:
            s = N('ShaderNodeSeparateColor'); L(image(slug, 'arm', metres), s.inputs[0]); L(math_('MULTIPLY', s.outputs[1], rough), p.inputs['Roughness'])
    mul = N('ShaderNodeVectorMath'); mul.operation = 'SCALE'; L(base, mul.inputs[0]); L(shade, mul.inputs['Scale']); L(mul.outputs[0], p.inputs['Base Color'])
    surf = p.outputs[0]
    if name in ('PaintRed', 'CarPaint'):
        p.inputs['Coat Weight'].default_value = 1; p.inputs['Coat Roughness'].default_value = .05
    if leaf:
        t = N('ShaderNodeBsdfTranslucent'); L(mul.outputs[0], t.inputs[0]); mx = N('ShaderNodeMixShader'); mx.inputs[0].default_value = .35; L(surf, mx.inputs[1]); L(t.outputs[0], mx.inputs[2]); surf = mx.outputs[0]
    lp, e, mx = N('ShaderNodeLightPath'), N('ShaderNodeEmission'), N('ShaderNodeMixShader')        # haze by distance, for the camera only
    e.inputs[0].default_value = (*HAZE, 1)
    far = math_('SUBTRACT', 1, math_('POWER', 2.718, math_('MULTIPLY', math_('MAXIMUM', math_('SUBTRACT', lp.outputs['Ray Length'], 25), 0), -FOG)))
    L(math_('MULTIPLY', far, lp.outputs['Is Camera Ray']), mx.inputs[0]); L(surf, mx.inputs[1]); L(e.outputs[0], mx.inputs[2]); L(mx.outputs[0], out.inputs[0])
    return m


for n, (slug, metres, colour, rough, metal) in TABLES['SURFACES'].items():
    material(n, colour, slug, metres, rough, metal)
for n, colour in TABLES['LEAVES'].items():
    material(n, colour, rough=.62, leaf=True)


# ------------------------------------------------------------------------------------------- world
def world_mesh(name, mat):
    raw = open(os.path.join(DUMP, name + '.mesh'), 'rb').read()
    nv, ni = np.frombuffer(raw, '<i4', 2)
    v = np.frombuffer(raw, '<f4', nv * 5, 8).reshape(-1, 5)
    c = np.frombuffer(raw, '<f4', nv * 4, 8 + nv * 20).reshape(-1, 4)
    tri = np.frombuffer(raw, '<i4', ni, 8 + nv * 36)
    me = bpy.data.meshes.new(name)
    me.vertices.add(nv); me.vertices.foreach_set('co', v[:, :3].ravel())
    me.loops.add(ni); me.loops.foreach_set('vertex_index', tri)
    me.polygons.add(ni // 3); me.polygons.foreach_set('loop_start', np.arange(0, ni, 3))
    me.polygons.foreach_set('use_smooth', np.full(ni // 3, name == 'ground'))
    me.uv_layers.new(name='UVMap').data.foreach_set('uv', v[tri, 3:].ravel())
    me.color_attributes.new('Col', 'FLOAT_COLOR', 'POINT').data.foreach_set('color', c.ravel())
    me.update(calc_edges=True)
    me.materials.append(mat)
    scene.collection.objects.link(bpy.data.objects.new(name, me))


S = TABLES['SURFACES']
world_mesh('ground', material('Ground', slug='withered_grass', metres=2.5, slug2='rock_face_03', metres2=6, vertex=True, rough=.92))
world_mesh('road', bpy.data.materials['M_Asphalt']); world_mesh('lines', bpy.data.materials['M_RoadPaint']); world_mesh('decktop', bpy.data.materials['M_Asphalt'])
world_mesh('deckstone', material('DeckStone', slug='castle_brick_07', metres=4, vertex=True, tint=.42, rough=.88)); world_mesh('cables', bpy.data.materials['M_Steel'])
world_mesh('bridge', material('Planks', slug='weathered_planks', metres=2, vertex=True, rough=.9)); world_mesh('water', material('Water', (.012, .055, .058), rough=.07))


def put(name, p, q, s=1.0):
    o = bpy.data.objects.new(name, MESH[name]); o.location = p; o.rotation_mode = 'QUATERNION'; o.rotation_quaternion = q; o.scale = (s, s, s)
    scene.collection.objects.link(o)
    return o


frame = [l.split() for l in open(os.path.join(DUMP, SHOT + '.frame'))]
hero = next(l for l in frame if l[0] in ('truck', 'hauler'))
P, Q, steer = Vector(map(float, hero[1:4])), Quaternion(map(float, hero[4:8])), float(hero[8])
KINDS = ('TreeA', 'TreeB', 'Bush', 'Grass', 'Rock', 'HouseA', 'HouseB', 'HouseC', 'Church', 'Barn', 'Fence', 'Hay', 'Tower', 'Pole', 'Wanted', 'House')
for l in open(os.path.join(DUMP, 'props.txt')):
    a = l.split(); k = KINDS[int(a[0])]; p = Vector(map(float, a[1:4])); d = (p - P).length
    if (k == 'Grass' and d > 90) or (k == 'Bush' and d > 320): continue
    put(k, p, Quaternion(map(float, a[4:8])), float(a[8]))
wheels = [l for l in frame if l[0] == 'wheel']
if hero[0] == 'truck':
    put('Truck', P, Q); axles = ((2.35, .95, 0, True), (-1.75, .95, 2, False))
else:
    put('Hauler', P, Q); axles = ((6.2, 1.12, 0, True), (4.42, 1.12, 0, False), (3.35, 1.12, 0, False), (-4.5, 1.12, 2, False), (-5.6, 1.12, 2, False), (-6.7, 1.12, 2, False))
for x, y, phys, st in axles:
    for i, s in enumerate((1, -1)):
        w = wheels[phys + i]; lift = max(-.05, min(.22, float(w[1]) - .10)) if float(w[1]) else -.09
        put('Wheel', P + Q @ Vector((x, s * y, .52 + lift)), Q @ Quaternion((0, 0, 1), (steer if st else 0) + (0 if s > 0 else math.pi)) @ Quaternion((0, 1, 0), s * float(w[2])))
paints = ((.08, .19, .36), (.62, .55, .40), (.05, .17, .11), (.45, .12, .05), (.50, .52, .52), (.03, .03, .035))
for l in frame:
    p, q = (Vector(map(float, l[1:4])), Quaternion(map(float, l[4:8]))) if len(l) > 7 else (None, None)
    if l[0] == 'cow': put('Cow', p, q)
    if l[0] == 'bale': put('Hay', p, q)
    if l[0] == 'car': put('Car', p, q)
    if l[0] == 'house': put('House', p, q); put('HouseStraps', p, q)

# ------------------------------------------------------------------------------------------- light and camera
def cylinder(name, r, x0, x1, mat):
    me = bpy.data.meshes.new(name); n = 48; ring = [(math.cos(2 * math.pi * i / n) * r, math.sin(2 * math.pi * i / n) * r) for i in range(n)]
    me.from_pydata([(x0, *c) for c in ring] + [(x1, *c) for c in ring], [], [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)] + [tuple(range(n)), tuple(range(n, 2 * n))])
    me.materials.append(mat); o = bpy.data.objects.new(name, me); scene.collection.objects.link(o); o.visible_shadow = False; o.visible_diffuse = False
cylinder('tube', .8, -620, 620, material('Tube', emit=(9, 8.4, 7.2)))
for x in (-621, 620): cylinder('end', 165, x, x + 1, material('End', emit=HAZE))
for dx, power, shadow in ((26, 1.9e6, True), (-250, 8e5, False), (250, 8e5, False), (500, 8e5, False), (-500, 8e5, False)):
    l = bpy.data.lights.new('sun', 'POINT'); l.energy = power * (max(.2, math.hypot(P.y, P.z) / 160) if shadow else 1);        # the tube is a long line: twice as near is twice, not four times, as bright
    l.color = (1, .91, .76); l.shadow_soft_size = 1.2; l.use_shadow = shadow
    o = bpy.data.objects.new('sun', l); o.location = (P.x + dx if abs(dx) < 100 else dx, 0, 0); scene.collection.objects.link(o)
sky = bpy.data.worlds.new('sky'); scene.world = sky; sky.use_nodes = True
bg = next(n for n in sky.node_tree.nodes if n.type == 'BACKGROUND'); bg.inputs[0].default_value = (.6, .72, .85, 1); bg.inputs[1].default_value = .55
for o in bpy.data.objects:                     # the shell would keep the ambient light out; Unreal's sky light has no such wall
    if o.name == 'ground': o.visible_diffuse = False

up = Vector((0, -P.y, -P.z)).normalized(); fwd = Q @ Vector((1, 0, 0)); fwd = (fwd - up * fwd.dot(up)).normalized(); side = fwd.cross(up)
SHOTS = {        # behind, right, up / look ahead, right, up / lens
    'drive': ((-12.5, 4.5, 4.2), (12, -1.5, 9), 19), 'float': ((1.5, 12.5, 1.2), (-.3, 0, 4.6), 25), 'bridge': ((-13, 6, 5.5), (6, -1, 3), 25),
    'gap': ((-4, 33, 8), (3, 0, 5), 24), 'town': ((-15, 9, 3.4), (10, -4, 8), 20)}
e, t, lens = SHOTS[SHOT]
eye, look = P + fwd * e[0] + side * e[1] + up * e[2], P + fwd * t[0] + side * t[1] + up * t[2]
z = (eye - look).normalized(); x = up.cross(z).normalized(); y = z.cross(x)
cam = bpy.data.cameras.new('cam'); cam.lens = lens; cam.sensor_fit = 'AUTO'; cam.clip_end = 2000
co = bpy.data.objects.new('cam', cam); co.matrix_world = Matrix.Translation(eye) @ Matrix((x, y, z)).transposed().to_4x4(); scene.collection.objects.link(co); scene.camera = co

r = scene.render
r.engine = 'CYCLES'; r.resolution_x, r.resolution_y = W, H; r.resolution_percentage = 100; r.filepath = os.path.abspath(OUT)
c = scene.cycles; c.samples = SAMPLES; c.use_denoising = True; c.max_bounces = 4; c.diffuse_bounces = 2; c.transparent_max_bounces = 4; c.use_adaptive_sampling = True
scene.view_settings.view_transform = 'AgX'; scene.view_settings.look = 'AgX - Medium High Contrast'
bpy.ops.render.render(write_still=True)
