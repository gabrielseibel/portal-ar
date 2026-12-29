"""Models every object of Uptown Haul and exports one FBX each.
   blender -b -P build_assets.py            or            python build_assets.py   (with the bpy module)
Local X = forward, Z = up, metres. Material slots carry the names the Unreal set-up script looks for."""
import bpy, bmesh, math, os, random, sys
from math import sin, cos, pi, radians
from mathutils import Vector as V, Matrix, noise

HERE = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(HERE, '..', 'fbx'); os.makedirs(OUT, exist_ok=True)
SLOTS = dict(  # preview colours (linear), roughness, metal; the real materials are made in Unreal
    PaintRed=((.42, .018, .012), .3, .1), Chrome=((.75, .75, .76), .12, 1), Steel=((.32, .32, .33), .45, 1), Rubber=((.018, .018, .018), .85, 0), Glass=((.02, .03, .035), .05, 0), Black=((.012, .012, .012), .6, 0),
    Wood=((.20, .125, .065), .8, 0), Rim=((.62, .60, .55), .4, .2), LampFront=((.9, .85, .7), .1, 0), LampRear=((.5, .02, .01), .2, 0), CarPaint=((.10, .22, .40), .3, .1),
    CowWhite=((.72, .68, .62), .75, 0), CowBlack=((.018, .016, .015), .6, 0), CowPink=((.62, .32, .28), .6, 0), Horn=((.45, .38, .28), .5, 0),
    Clapboard=((.76, .70, .55), .6, 0), Trim=((.80, .79, .75), .5, 0), Shutter=((.03, .16, .085), .5, 0), Slate=((.085, .095, .11), .6, 0), Tile=((.36, .105, .055), .75, 0), PlasterA=((.70, .62, .48), .85, 0), PlasterB=((.76, .72, .64), .85, 0), PlasterC=((.62, .46, .32), .85, 0),
    Stone=((.42, .39, .34), .85, 0), Brick=((.33, .13, .085), .85, 0), Window=((.02, .025, .03), .05, 0), BarnWood=((.33, .29, .25), .85, 0), BarnRoof=((.10, .105, .115), .55, .3), Lettering=((.85, .84, .80), .6, 0), SignInk=((.03, .07, .05), .6, 0),
    Bark=((.11, .075, .05), .9, 0), LeafA=((.050, .105, .020), .6, 0), LeafB=((.035, .078, .020), .6, 0), LeafBush=((.060, .100, .022), .6, 0), Blade=((.13, .17, .045), .7, 0), Rock=((.30, .275, .235), .9, 0), Hay=((.55, .38, .13), .9, 0), Strap=((.85, .22, .03), .6, 0), Flower=((.6, .05, .06), .7, 0), Skin=((.5, .3, .2), .6, 0))


def mat(name):
    m = bpy.data.materials.get('M_' + name)
    if not m:
        c, r, k = SLOTS[name]; m = bpy.data.materials.new('M_' + name); m.use_nodes = True; b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
        b.inputs['Base Color'].default_value = (*c, 1); b.inputs['Roughness'].default_value = r; b.inputs['Metallic'].default_value = k; m.diffuse_color = (*c, 1)
    return m


class Kit:
    """Collects shapes; every shape names its material."""
    def __init__(self): self.bm = bmesh.new(); self.mats = []; self.M = Matrix(); self.flat = self.bm.faces.layers.int.new('flat')
    def slot(self, n):
        if n not in self.mats: self.mats.append(n)
        return self.mats.index(n)
    def v(self, p): return self.bm.verts.new(self.M @ V(p))
    def face(self, vs, m, smooth=True):
        try: f = self.bm.faces.new(vs)
        except ValueError: return None
        f.material_index = self.slot(m); f.smooth = smooth; return f
    def poly(self, pts, m): return self.face([self.v(p) for p in pts], m, False)
    def box(self, c, s, m, rot=None, taper=1.0):
        c = V(c); h = V(s) / 2; R = rot or Matrix(); q = []
        for z in (-1, 1):
            for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                k = taper if z > 0 else 1; q.append(self.v(c + R.to_3x3() @ V((x * h.x * k, y * h.y * k, z * h.z))))
        for f in ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)): self.face([q[i] for i in f], m, False)
    def prism(self, prof, a, b, m, axis='Y'):   # profile in the two other axes, counter-clockwise
        put = {'Y': lambda p, t: (p[0], t, p[1]), 'X': lambda p, t: (t, p[0], p[1])}[axis]
        A = [self.v(put(p, a)) for p in prof]; B = [self.v(put(p, b)) for p in prof]; n = len(prof); fs = []
        for i in range(n): fs.append(self.face([A[i], A[(i + 1) % n], B[(i + 1) % n], B[i]], m, False))
        fs += [self.face(A[::-1], m, False), self.face(B, m, False)]; bmesh.ops.recalc_face_normals(self.bm, faces=[f for f in fs if f])
    def rings(self, rings, m, caps=True, close=True):    # loft
        R = [[self.v(p) for p in r] for r in rings]; n = len(R[0]); fs = []
        for a, b in zip(R, R[1:]):
            for i in range(n if close else n - 1): fs.append(self.face([a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]], m))
        if caps: fs += [self.face(R[0][::-1], m, False), self.face(R[-1], m, False)]
        bmesh.ops.recalc_face_normals(self.bm, faces=[f for f in fs if f]); return R
    def tube(self, pts, r, m, n=8):
        pts = [V(p) for p in pts]; rs = r if isinstance(r, (list, tuple)) else [r] * len(pts); out = []; up = None
        for i, p in enumerate(pts):
            d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized(); s = d.cross(V((0, 0, 1)) if abs(d.z) < .95 else V((1, 0, 0))).normalized() if up is None else (up - d * up.dot(d)).normalized(); up = s; t = d.cross(s)
            out.append([p + (s * cos(a) + t * sin(a)) * rs[i] for a in [2 * pi * k / n for k in range(n)]])
        self.rings(out, m)
    def lathe(self, prof, m, c=(0, 0, 0), axis='Y', n=32):  # prof = (radius, along)
        c = V(c); f = {'Y': lambda r, h, a: (r * cos(a), h, r * sin(a)), 'X': lambda r, h, a: (h, r * cos(a), r * sin(a)), 'Z': lambda r, h, a: (r * cos(a), r * sin(a), h)}[axis]
        self.rings([[c + V(f(r, h, 2 * pi * k / n)) for k in range(n)] for r, h in prof], m, caps=False)
    def ball(self, c, r, m, sub=2, scale=(1, 1, 1)):
        g = bmesh.ops.create_icosphere(self.bm, subdivisions=sub, radius=r, matrix=self.M @ Matrix.Translation(c) @ Matrix.Diagonal((*scale, 1)))
        for f in {f for v in g['verts'] for f in v.link_faces}: f.material_index = self.slot(m); f.smooth = True
    def text(self, s, size, m, place, align='CENTER'):     # place: matrix, text lies in its XY plane
        c = bpy.data.curves.new('t', 'FONT'); c.body = s; c.size = size; c.align_x = align; c.align_y = 'CENTER'; c.offset = size * .018; c.extrude = .008; o = bpy.data.objects.new('t', c); bpy.context.collection.objects.link(o)
        bpy.context.view_layer.update(); me = o.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh(); vs = [self.v(place @ v.co) for v in me.vertices]
        for p in me.polygons: self.face([vs[i] for i in p.vertices], m, False)
        bpy.data.objects.remove(o)
    def done(self, name, bevel=0, angle=38, post=None):
        bmesh.ops.remove_doubles(self.bm, verts=self.bm.verts, dist=1e-5) if bevel else None
        me = bpy.data.meshes.new('SM_' + name); self.bm.to_mesh(me); self.bm.free()
        for n in self.mats: me.materials.append(mat(n))
        o = bpy.data.objects.new('SM_' + name, me); bpy.context.collection.objects.link(o)
        if bevel:
            b = o.modifiers.new('b', 'BEVEL'); b.width = bevel; b.segments = 2; b.limit_method = 'ANGLE'; b.angle_limit = radians(42); b.harden_normals = False
            me2 = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); o.modifiers.clear(); o.data = me2; me = me2; me.name = 'SM_' + name
        for p in me.polygons: p.use_smooth = True
        me.set_sharp_from_angle(angle=radians(angle))
        if post: post(o)
        uv = me.uv_layers.new(name='UV') if not me.uv_layers else me.uv_layers[0]                                    # box projection, 1 uv = 1 metre
        for p in me.polygons:
            n = p.normal; a = max(range(3), key=lambda i: abs(n[i]))
            for li in p.loop_indices:
                c = me.vertices[me.loops[li].vertex_index].co; uv.data[li].uv = (c.y, c.z) if a == 0 else (c.x, c.z) if a == 1 else (c.x, c.y)
        return o


def sq(x, w, z0, z1, k=3.2, n=28, dy=0):     # rounded cross section across the vehicle
    r = []
    for i in range(n):
        a = 2 * pi * i / n; c, s = cos(a), sin(a); r.append((x, dy + w * math.copysign(abs(c) ** (2 / k), c), (z0 + z1) / 2 + (z1 - z0) / 2 * math.copysign(abs(s) ** (2 / k), s)))
    return r


def fender(k, x, y, r, w, m='PaintRed', a0=-8, a1=188, tail=0):
    R = []
    for i in range(19):
        a = radians(a0 + (a1 - a0) * i / 18); rr = r + (tail * max(0, (i - 12) / 6) ** 1.5); R.append([(x + cos(a) * (rr + t), y + u, .52 + sin(a) * (rr + t)) for u, t in ((-w, 0), (-w * .92, .07), (-w * .5, .115), (0, .125), (w * .5, .115), (w * .92, .07), (w, 0), (w * .8, -.012), (0, .06), (-w * .8, -.012))])
    k.rings(R, m)


def cab(k, x0, x1, w, z0, roof, nose, nw, nz):           # rounded cab and long bonnet, 1940s
    k.rings([sq(x0 + .02, w * .90, z0, roof - .12, 5), sq(x0 + .10, w * .98, z0, roof - .02, 5), sq((x0 + x1) / 2, w, z0, roof, 5), sq(x1 - .16, w * .985, z0, roof - .035, 5), sq(x1 - .02, w * .955, z0, roof - .15, 5), sq(x1 + .22, w * .90, z0, nz + .16, 4), sq(x1 + .30, w * .84, z0, nz + .06, 4)], 'PaintRed')
    k.rings([sq(x1 + .20, w * .74, z0 + .05, nz + .06, 3.4), sq((x1 + nose) / 2 + .1, nw * 1.12, z0 + .05, nz + .02, 3), sq(nose - .22, nw, z0 + .05, nz - .03, 2.8), sq(nose - .05, nw * .92, z0 + .08, nz - .10, 2.6)], 'PaintRed')
    k.rings([sq(nose - .06, nw * .82, z0 + .13, nz - .17, 2.6), sq(nose + .01, nw * .78, z0 + .16, nz - .20, 2.6)], 'Black')
    for i in range(9): z = z0 + .22 + i * (nz - z0 - .48) / 8; h = nw * .80 * math.sqrt(max(.05, 1 - (abs(i - 4) / 5.2) ** 3)); k.tube([(nose - .03, -h, z), (nose + .035, -h * .5, z), (nose + .05, 0, z), (nose + .035, h * .5, z), (nose - .03, h, z)], .014, 'Chrome', 6)
    k.rings([sq(nose - .08, nw * .90, z0 + .09, nz - .11, 2.6), sq(nose + .005, nw * .90, z0 + .09, nz - .11, 2.6), sq(nose + .005, nw * .80, z0 + .14, nz - .16, 2.6)], 'Chrome', caps=False)
    zs0, zs1 = nz + .20, roof - .26                                          # glass: slightly proud dark panes with a chrome frame
    for s in (-1, 1):
        k.prism([(x1 + .235, zs0), (x1 + .245, zs0 + .02), (x1 + .012, zs1), (x1 - .02, zs1)], s * .035, s * w * .80, 'Glass')
        k.prism([(x0 + .30, zs0 - .02), (x1 - .06, zs0 - .02), (x1 - .20, zs1 + .04), (x0 + .36, zs1 + .04)], s * w * .985, s * w * 1.012, 'Glass')
        k.tube([(x1 - .02, s * w * 1.01, z0 + .08), (x1 - .02, s * w * 1.015, nz + .1), (x1 - .2, s * w * 1.0, zs1 + .10)], .008, 'Black', 5); k.tube([(x0 + .22, s * w * 1.01, z0 + .08), (x0 + .22, s * w * 1.01, zs1 + .1)], .008, 'Black', 5)
        k.box((x0 + .40, s * w * 1.03, nz + .02), (.15, .03, .03), 'Chrome')
        k.tube([(x1 - .05, s * w, nz + .28), (x1 + .10, s * (w + .20), nz + .40)], .012, 'Chrome', 6); k.box((x1 + .11, s * (w + .25), nz + .42), (.03, .16, .24), 'Chrome')
        for i in range(7): k.box((x1 + .48 + i * .075, s * (nw * 1.115 + .004 - i * .004), nz - .32), (.022, .02, .26), 'Black')
    k.prism([(x0 - .02, zs0 + .04), (x0 + .03, zs0 + .04), (x0 + .05, zs1), (x0, zs1)], -.42, .42, 'Glass'); k.tube([(x1 - .05, -w * .9, roof - .10), (x1 + .10, 0, roof - .10), (x1 - .05, w * .9, roof - .10)], .035, 'PaintRed', 8)
    k.tube([(x1 + .3, 0, nz + .075), (nose - .2, 0, nz - .02), (nose - .02, 0, nz - .12)], .014, 'Chrome', 6)


def truck():
    k = Kit(); cab(k, 1.16, 2.12, .93, .72, 2.36, 3.28, .47, 1.62)
    for s in (-1, 1):
        fender(k, 2.35, s * .93, .60, .27, a0=-14, a1=200, tail=.10); k.box((1.35, s * .98, .56), (1.05, .36, .06), 'Black'); fender(k, -1.75, s * .95, .60, .26, 'Black', 25, 155)
        k.lathe([(.001, .13), (.10, .125), (.145, .10), (.150, .07)], 'LampFront', (3.02, s * .80, 1.24), 'X', 20); k.lathe([(.150, .06), (.166, .085), (.168, .04), (.15, -.08), (.09, -.2), (.002, -.24)], 'Chrome', (3.02, s * .80, 1.24), 'X', 20); k.tube([(2.95, s * .80, 1.16), (2.92, s * .82, 1.02)], .03, 'PaintRed')
        k.tube([(1.0, s * .72, .7), (1.0, s * .72, 2.55), (.96, s * .72, 2.72), (.86, s * .72, 2.80)], .052, 'Chrome', 12); k.lathe([(.075, 1.35), (.078, 1.4), (.078, 2.1), (.075, 2.15)], 'Chrome', (1.0, s * .72, 0), 'Z', 12)
        k.box((-.9, s * .42, .74), (5.2, .10, .20), 'Black'); k.box((-3.47, s * .80, .92), (.05, .13, .09), 'LampRear')
        for z in (1.34, 1.62, 1.92, 2.24): k.box((-1.10, s * 1.10, z), (4.62, .035, .15), 'PaintRed')                    # stake sides
        for i in range(7): k.box((-3.33 + i * .745, s * 1.055, 1.70), (.075, .06, 1.24), 'PaintRed')
    for z in (1.34, 1.62, 1.92, 2.24): k.box((-3.40, 0, z), (.035, 2.16, .15), 'PaintRed'); k.box((1.10, 0, z), (.035, 2.10, .15), 'PaintRed')
    for y in (-.7, 0, .7): k.box((-3.36, y, 1.7), (.05, .08, 1.24), 'PaintRed'); k.box((1.07, y, 1.70), (.05, .08, 1.24), 'PaintRed')
    for i in range(11): k.box((-1.13, -.98 + i * .196, 1.08), (4.62, .188, .05), 'Wood')
    k.box((-1.13, 0, 1.00), (4.66, 2.24, .10), 'PaintRed'); k.box((3.42, 0, .66), (.07, 2.05, .19), 'Chrome'); k.box((-3.44, 0, .66), (.06, 1.9, .14), 'Black'); k.box((-3.475, 0, .87), (.02, .42, .13), 'Trim')
    for x in (2.35, -1.75): k.tube([(x, -.95, .52), (x, .95, .52)], .06, 'Black')
    k.tube([(-1.75, -.02, .56), (1.6, -.02, .72)], .045, 'Steel'); k.lathe([(.05, -.18), (.2, -.1), (.2, .1), (.05, .18)], 'Black', (-1.75, 0, .52), 'Y', 14); k.box((-.6, .78, .62), (.9, .34, .38), 'Steel')
    return k.done('Truck', .008)


def wheel():
    k = Kit(); k.lathe([(.30, -.115), (.33, -.135), (.43, -.145), (.49, -.125), (.515, -.095), (.515, -.052), (.503, -.046), (.503, -.034), (.515, -.028), (.515, .028), (.503, .034), (.503, .046), (.515, .052), (.515, .095), (.49, .125), (.43, .145), (.33, .135), (.30, .115)], 'Rubber', n=44)
    k.lathe([(.31, -.12), (.31, .12), (.325, .128), (.318, .10), (.285, .075), (.262, .015), (.20, .02), (.13, .075), (.115, .10), (.09, .125), (.002, .13)], 'Rim', n=36); k.lathe([(.31, -.12), (.27, -.02), (.10, .0), (.002, .0)], 'Black', n=24)
    for i in range(6): a = i * pi / 3; k.lathe([(.034, .024), (.03, .030), (.002, .030)], 'Black', (cos(a) * .232, 0, sin(a) * .232), n=12); k.lathe([(.013, .075), (.013, .095), (.002, .098)], 'Chrome', (cos(a + .5) * .10, 0, sin(a + .5) * .10), n=6)
    return k.done('Wheel', 0, 32)


def hauler():
    k = Kit(); cab(k, 4.75, 5.80, 1.0, .74, 2.62, 7.52, .52, 1.80)
    for s in (-1, 1):
        fender(k, 6.2, s * 1.10, .61, .28, a0=-10, a1=196, tail=.12); k.box((5.05, s * 1.02, .58), (1.4, .42, .07), 'Black'); k.lathe([(.001, .13), (.10, .125), (.150, .10), (.155, .07)], 'LampFront', (7.12, s * .92, 1.34), 'X', 20); k.lathe([(.155, .06), (.172, .085), (.174, .04), (.15, -.08), (.09, -.2), (.002, -.24)], 'Chrome', (7.12, s * .92, 1.34), 'X', 20)
        k.tube([(4.55, s * .82, .8), (4.55, s * .82, 3.25), (4.50, s * .82, 3.42), (4.38, s * .82, 3.52)], .065, 'Chrome', 12); k.lathe([(.095, 1.5), (.098, 1.55), (.098, 2.6), (.095, 2.65)], 'Chrome', (4.55, s * .82, 0), 'Z', 14); k.lathe([(.002, -.62), (.22, -.60), (.235, -.56), (.235, .56), (.22, .60), (.002, .62)], 'Chrome', (4.95, s * 1.0, .74), 'X', 20)
        k.box((4.0, s * .42, .80), (3.4, .11, .24), 'Black'); fender(k, 3.35, s * 1.10, .60, .28, 'PaintRed', 30, 150); fender(k, 4.42, s * 1.10, .60, .28, 'PaintRed', 30, 150)
        k.box((-2.3, s * 1.52, 1.02), (10.4, .10, .24), 'PaintRed'); k.box((-2.3, s * .5, .92), (10.2, .16, .24), 'PaintRed'); k.box((-7.52, s * 1.25, 1.02), (.04, .3, .12), 'LampRear')
        for i in range(9): k.box((-6.9 + i * 1.18, s * 1.585, 1.02), (.10, .03, .10), 'Strap')
        k.prism([(2.9, .92), (3.2, .92), (3.9, 1.36), (3.9, 1.50), (2.9, 1.14)], s * .5 - .1, s * .5 + .1, 'PaintRed')
    for i in range(15): k.box((-2.2, -1.42 + i * .203, 1.12), (10.3, .19, .05), 'Wood')
    k.box((3.7, 0, 1.43), (1.7, 1.3, .12), 'PaintRed'); k.lathe([(.34, 1.28), (.36, 1.30), (.36, 1.38), (.002, 1.38)], 'Black', (3.9, 0, 0), 'Z', 20); k.box((7.66, 0, .66), (.08, 2.35, .24), 'Chrome'); k.box((-7.5, 0, .98), (.08, 3.0, .22), 'PaintRed')
    for i in range(5): k.lathe([(.03, 0), (.045, .04), (.03, .09), (.002, .1)], 'Strap', (5.3, -.6 + i * .3, 2.60), 'Z', 10)
    for x in (6.2, 4.42, 3.35, -4.5, -5.6, -6.7): k.tube([(x, -1.1, .52), (x, 1.1, .52)], .065, 'Black')
    return k.done('Hauler', .009)


def window(k, c, w, h, out, side, frame='Trim', bars=(2, 2), sill=True, shutter=None, lit='Window'):
    """c = centre on the wall, out = unit vector away from the wall, side = unit vector along it"""
    c, out, side, up = V(c), V(out), V(side), V((0, 0, 1)); R = Matrix((side, out, up)).transposed()
    def b(x, y, z, sx, sy, sz, m): k.box(c + side * x + out * y + up * z, (sx, sy, sz), m, R)
    b(0, .005, 0, w, .02, h, lit)
    for s in (-1, 1): b(s * (w / 2 + .035), .03, 0, .09, .09, h + .16, frame); b(0, .03, s * (h / 2 + .035), w + .16, .09, .09, frame)
    for i in range(1, bars[0]): b(-w / 2 + w * i / bars[0], .02, 0, .035, .035, h, frame)
    for i in range(1, bars[1]): b(0, .02, -h / 2 + h * i / bars[1], w, .035, .035, frame)
    if sill: b(0, .07, -h / 2 - .09, w + .26, .18, .06, frame)
    if shutter:
        for s in (-1, 1):
            b(s * (w / 2 + .30), .03, 0, .42, .05, h + .10, shutter)
            for i in range(9): b(s * (w / 2 + .30), .06, -h / 2 + (i + .5) * h / 9, .32, .02, .035, shutter)


def big_house():       # the house that wants to move: 8.4 x 4.7 m, two floors, front to +Y
    k = Kit(); L, W, H = 4.2, 2.35, 5.2; k.box((0, 0, H / 2), (2 * L, 2 * W, H), 'Clapboard'); n = 32
    for i in range(n):
        z = (i + .5) * H / n
        for s in (-1, 1): k.prism([(s * W, z - H / n / 2), (s * (W + .028), z - H / n / 2), (s * (W + .006), z + H / n / 2), (s * W, z + H / n / 2)], -L, L, 'Clapboard', 'X'); k.prism([(s * L, z - H / n / 2), (s * (L + .028), z - H / n / 2), (s * (L + .006), z + H / n / 2), (s * L, z + H / n / 2)], -W, W, 'Clapboard')
    for x in (-1, 1):
        for y in (-1, 1): k.box((x * L, y * W, H / 2), (.20, .20, H), 'Trim')
        k.prism([(-W - .02, H), (W + .02, H), (0, H + 1.95)], x * L - .02 * x, x * (L + .02), 'Clapboard', 'X')
    for s in (-1, 1): k.prism([(s * (W + .42), H - .30), (s * (W + .42), H - .16), (0, H + 2.12), (0, H + 1.95)], -L - .35, L + .35, 'Slate', 'X'); k.box((0, s * (W + .40), H - .28), (2 * L + .7, .10, .16), 'Trim')
    k.box((0, 0, H + 2.10), (2 * L + .7, .22, .10), 'Slate'); k.box((0, 0, .12), (2 * L + .10, 2 * W + .10, .24), 'Stone'); k.box((2.2, -.7, H + 2.0), (.75, .75, 1.9), 'Brick'); k.box((2.2, -.7, H + 2.98), (.90, .90, .14), 'Stone')
    for sy in (-1, 1):
        for x in (-2.75, 0, 2.75):
            window(k, (x, sy * (W + .032), 3.95), 1.0 if x else .72, 1.45, (0, sy, 0), (1, 0, 0), bars=(2, 4), shutter='Shutter')
            if x or sy < 0: window(k, (x, sy * (W + .032), 1.45), 1.0, 1.55, (0, sy, 0), (1, 0, 0), bars=(2, 4), shutter='Shutter')
    for x in (-1, 1): window(k, (x * (L + .032), 0, 3.95), .9, 1.4, (x, 0, 0), (0, 1, 0), bars=(2, 4)); window(k, (x * (L + .032), 0, 1.45), .9, 1.5, (x, 0, 0), (0, 1, 0), bars=(2, 4))
    y = W; k.box((0, y + .03, 1.32), (1.0, .08, 2.14), 'Shutter'); k.box((0, y + .06, 2.48), (1.45, .16, .14), 'Trim')
    for s in (-1, 1): k.box((s * .60, y + .06, 1.30), (.16, .12, 2.3), 'Trim'); k.tube([(s * .85, y + .95, .28), (s * .85, y + .95, 2.55)], .07, 'Trim', 12); k.box((s * .25, y + .08, 1.75), (.34, .03, .75), 'Shutter'); k.box((s * .25, y + .08, .85), (.34, .03, .75), 'Shutter')
    k.box((0, y + .55, .14), (2.1, 1.1, .28), 'Stone'); k.box((0, y + .52, 2.62), (2.15, 1.15, .14), 'Trim'); k.prism([(-1.18, 2.69), (1.18, 2.69), (0, 3.22)], y, y + 1.16, 'Slate'); k.prism([(-.95, 2.72), (.95, 2.72), (0, 3.1)], y + 1.16, y + 1.18, 'Trim'); k.ball((.38, y + .10, 1.25), .035, 'Chrome')
    for x in (-2.75, 2.75):
        for z in (3.05, .50):
            k.box((x, y + .20, z), (1.15, .24, .18), 'Shutter'); random.seed(int(x * 9 + z * 5))
            for i in range(26): p = (x - .52 + random.random() * 1.04, y + .12 + random.random() * .2, z + .10 + random.random() * .12); k.ball(p, .045 + .02 * random.random(), 'Flower' if i % 3 == 0 else 'LeafBush', 1)
    return k.done('House', .006)


def straps():
    k = Kit(); L, W, H = 4.2, 2.35, 5.2
    for x in (-3.5, -1.42, 1.42, 3.5):
        P = [(W + .10, 0), (W + .10, H - .34), (W + .46, H - .32), (W + .47, H - .12), (.03, H + 2.19)]; P = P + [(-a, b) for a, b in P[::-1]]
        for a, b in zip(P, P[1:]):
            d = V((0, b[0] - a[0], b[1] - a[1])); n = V((1, 0, 0)).cross(d).normalized() * .012; A, B = V((x, *a)), V((x, *b)); e = V((.085, 0, 0)); q = [k.v(p) for p in (A - e - n, A + e - n, B + e - n, B - e - n, A - e + n, A + e + n, B + e + n, B - e + n)]
            for f in ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)): k.face([q[i] for i in f], 'Strap', False)
    return k.done('HouseStraps')


def cow():             # one smooth body from overlapping parts, origin .48 above the hooves
    parts = []
    def ell(c, s, r=0): parts.append((V(c), V(s), r))
    ell((0, 0, 1.02), (.70, .33, .36)); ell((.45, 0, 1.06), (.36, .29, .35)); ell((-.52, 0, 1.08), (.36, .31, .33)); ell((-.1, 0, .88), (.55, .31, .28)); ell((.78, 0, 1.20), (.30, .15, .24), -.5); ell((.98, 0, 1.34), (.22, .13, .18), -.4); ell((1.17, 0, 1.38), (.18, .125, .145)); ell((1.34, 0, 1.28), (.19, .095, .105), .45); ell((1.44, 0, 1.22), (.09, .10, .085)); ell((-.80, 0, 1.18), (.10, .12, .14))
    bm = bmesh.new()
    def cap(a, b, ra, rb):
        a, b = V(a), V(b)
        for i in range(9): t = i / 8; bmesh.ops.create_icosphere(bm, subdivisions=2, radius=ra + (rb - ra) * t, matrix=Matrix.Translation(a.lerp(b, t)))
    for c, s, r in parts: bmesh.ops.create_icosphere(bm, subdivisions=3, radius=1, matrix=Matrix.Translation(c) @ Matrix.Rotation(r, 4, 'Y') @ Matrix.Diagonal((*s, 1)))
    for s in (-1, 1):
        cap((.50, s * .18, .95), (.52, s * .18, .52), .13, .068); cap((.52, s * .18, .52), (.50, s * .18, .10), .062, .048); cap((.50, s * .18, .10), (.52, s * .18, .04), .06, .068)
        cap((-.56, s * .19, .98), (-.50, s * .19, .62), .18, .085); cap((-.50, s * .19, .62), (-.62, s * .19, .44), .08, .058); cap((-.62, s * .19, .44), (-.58, s * .19, .10), .055, .048); cap((-.58, s * .19, .10), (-.56, s * .19, .04), .06, .068)
        cap((1.10, s * .11, 1.46), (1.06, s * .27, 1.45), .045, .035); cap((1.06, s * .24, 1.45), (1.07, s * .32, 1.42), .04, .015)
    cap((-.86, 0, 1.28), (-.95, 0, 1.10), .035, .028); cap((-.95, 0, 1.10), (-.93, 0, .62), .024, .02); cap((-.93, 0, .60), (-.93, 0, .45), .035, .045); cap((-.36, 0, .72), (-.40, 0, .62), .15, .11)
    me = bpy.data.meshes.new('c'); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new('SM_Cow', me); bpy.context.collection.objects.link(o)
    r = o.modifiers.new('r', 'REMESH'); r.mode = 'VOXEL'; r.voxel_size = .017; s = o.modifiers.new('s', 'SMOOTH'); s.factor = .5; s.iterations = 7; d = o.modifiers.new('d', 'DECIMATE'); d.ratio = .5
    me = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); bpy.data.objects.remove(o); k = Kit(); names = ('CowWhite', 'CowBlack', 'CowPink', 'Horn'); [k.slot(n) for n in names]
    vs = [k.v((v.co.x, v.co.y, v.co.z - .48)) for v in me.vertices]
    for p in me.polygons:
        c = p.center; n = noise.noise(V((c.x * 2.3 + 3.1, c.y * 2.6 + c.x * .4, c.z * 2.4 + 1.7))) + .25 * noise.noise(c * 7); m = 'CowBlack' if n > .04 else 'CowWhite'
        if c.x > 1.02 and c.z > 1.05: m = 'CowBlack' if abs(c.y) > .045 + max(0, 1.3 - c.x) * .1 else 'CowWhite'
        if c.x > 1.38 or (-.55 < c.x < -.2 and c.z < .70 and abs(c.y) < .15): m = 'CowPink'
        if c.z < .62 and abs(c.y) > .08: m = 'CowWhite'
        if c.z < .09: m = 'Horn'
        if c.x < -.84 and c.z < .64: m = 'CowBlack'
        k.face([vs[i] for i in p.vertices], m)
    for s in (-1, 1): k.ball((1.23, s * .112, .945), .024, 'Black', 2); k.ball((1.515, s * .045, .77), .014, 'Black', 1); k.tube([(1.10, s * .07, 1.03), (1.10, s * .14, 1.09), (1.13, s * .16, 1.17)], [.026, .02, .006], 'Horn', 7)
    return k.done('Cow', 0, 180)


def townhouse(name, w, d, floors, wall, roofh, seed, shutter):  # front towards +X
    random.seed(seed); k = Kit(); H = .35 + floors * 2.75; k.box((0, 0, H / 2 - .4), (d, w, H + .8), wall); k.box((0, 0, .10), (d + .12, w + .12, .75), 'Stone')
    for s in (-1, 1): k.prism([(s * (d / 2 + .45), H - .32), (s * (d / 2 + .45), H - .17), (0, H + roofh + .17), (0, H + roofh)], -w / 2 - .25, w / 2 + .25, 'Tile'); k.prism([(-d / 2, H), (d / 2, H), (0, H + roofh)], s * (w / 2 - .02), s * w / 2, wall); k.tube([(s * (d / 2 + .47), -w / 2 - .2, H - .30), (s * (d / 2 + .47), w / 2 + .2, H - .30)], .06, 'Steel', 8)
    k.box((0, 0, H + roofh + .14), (.30, w + .5, .12), 'Tile'); cx = random.choice((-1, 1)) * w * .28; k.box((d * .16, cx, H + roofh * .9), (.6, .8, roofh * .9 + .9), 'Brick'); k.box((d * .16, cx, H + roofh * 1.35 + .5), (.74, .94, .12), 'Stone')
    for i in range(2): k.lathe([(.10, 0), (.13, .05), (.10, .32), (.08, .32), (.002, .30)], 'Tile', (d * .16, cx - .2 + i * .4, H + roofh * 1.35 + .55), 'Z', 10)
    n = max(2, round(w / 2.6)); door = random.randrange(n)
    for s in (-1, 1):
        for f in range(floors):
            for i in range(n):
                y = -w / 2 + (i + .5) * w / n; z = .35 + f * 2.75 + 1.55
                if f == 0 and i == door and s > 0: k.box((s * (d / 2 + .02), y, 1.38), (.08, 1.0, 2.1), 'Shutter'); k.box((s * (d / 2 + .05), y, 2.52), (.16, 1.4, .16), 'Stone'); k.box((s * (d / 2 + .4), y, .30), (.8, 1.5, .24), 'Stone'); continue
                window(k, (s * d / 2, y, z), .95, 1.35, (s, 0, 0), (0, s, 0), 'Trim', (2, 3), True, shutter if random.random() < .85 else None)
        window(k, (0, s * w / 2, H + roofh * .32), .7, .9, (0, s, 0), (-s, 0, 0), bars=(2, 2)); window(k, (-d * .22, s * w / 2, 1.9), .8, 1.2, (0, s, 0), (-s, 0, 0))
    for s in (1,):
        y = random.choice((-1, 1)) * w * .24; x = d / 2 * .55; z = H + roofh * .45; k.box((x - .3, y, z), (1.6, 1.2, 1.3), wall); k.prism([(y - .78, z + .62), (y + .78, z + .62), (y, z + 1.25)], x - 1.6, x + .65, 'Tile', 'X'); window(k, (x + .5, y, z), .7, .85, (1, 0, 0), (0, 1, 0), bars=(2, 2), sill=False)
    return k.done(name)


def church():
    k = Kit(); k.box((-9, 0, 4.2), (20, 9.6, 10), 'PlasterB')
    for s in (-1, 1):
        k.prism([(s * 5.4, 8.7), (s * 5.4, 9.0), (0, 14.6), (0, 14.2)], -19.5, 1.0, 'Slate', 'X')
        for i in range(5):
            x = -17 + i * 3.7; k.box((x + 1.85, s * 5.0, 3.4), (.8, .9, 7.6), 'Stone', taper=.8); z = 4.6; k.box((x, s * 4.82, z), (1.2, .06, 3.4), 'Window'); k.lathe([(.60, 0), (.60, .06), (.002, .06)], 'Window', (x, s * 4.82 - .03, z + 1.7), 'Y', 20); k.lathe([(.60, -.05), (.60, .09), (.74, .09), (.74, -.05)], 'Stone', (x, s * 4.82, z + 1.7), 'Y', 20)
            for t in (-1, 1): k.box((x + t * .67, s * 4.85, z), (.14, .16, 3.5), 'Stone')
    k.prism([(-4.8, 9), (4.8, 9), (0, 14.2)], -19, -18.9, 'PlasterB', 'X'); T = 6.0; k.box((3.4, 0, 9.5), (T, T, 20.6), 'PlasterB'); k.box((3.4, 0, .3), (T + .5, T + .5, 1.6), 'Stone')
    for z in (7.2, 13.2, 19.7): k.box((3.4, 0, z), (T + .4, T + .4, .34), 'Stone')
    for s in (-1, 1):
        for t in (-1, 1): k.box((3.4 + s * T / 2, t * T / 2, 9.5), (.5, .5, 20.4), 'Stone')
    for q in range(4):
        R = Matrix.Rotation(q * pi / 2, 4, 'Z'); c = V((3.4, 0, 0)); k.M = Matrix.Translation(c) @ R; e = T / 2
        k.box((e + .02, 0, 16.4), (.08, 2.4, 3.6), 'Black')
        for i in range(8): k.box((e + .06, 0, 14.9 + i * .43), (.16, 2.3, .08), 'Slate', Matrix.Rotation(.5, 4, 'Y'))
        k.lathe([(1.25, 0), (1.25, .10), (1.12, .12), (.002, .12)], 'Black', (e, 0, 11), 'X', 32); k.lathe([(1.25, .0), (1.25, .16), (1.13, .16), (1.13, .1)], 'Trim', (e, 0, 11), 'X', 32)
        for h in range(12): a = h * pi / 6; k.box((e + .14, sin(a) * .95, 11 + cos(a) * .95), (.03, .07, .20), 'Trim', Matrix.Rotation(-a, 4, 'X'))
        k.box((e + .16, .25, 11.25), (.03, .08, .75), 'Trim', Matrix.Rotation(-.8, 4, 'X')); k.box((e + .16, -.1, 10.65), (.03, .06, .95), 'Trim', Matrix.Rotation(-.2, 4, 'X'))
        k.poly([(e + .45, -e - .45, 19.85), (e + .45, e + .45, 19.85), (1.9, 1.9, 22.6), (1.9, -1.9, 22.6)], 'Slate'); k.poly([(1.9, -1.9, 22.6), (1.9, 1.9, 22.6), (0, 0, 37)], 'Slate')
    k.M = Matrix(); k.tube([(3.4, 0, 36.6), (3.4, 0, 39)], .06, 'Steel'); k.box((3.4, 0, 38.3), (.07, .9, .07), 'Steel'); k.box((6.45, 0, 2.2), (.16, 2.0, 3.4), 'Wood'); k.box((6.5, 0, 4.1), (.3, 2.7, .4), 'Stone'); k.box((7.2, 0, .1), (1.5, 3.6, .5), 'Stone')
    return k.done('Church')


def arrow(k, x, y, s, P, m='Lettering'):
    k.poly([P @ V((x + a * s, y + b, 0)) for a, b in ((-1.0, -.16), (.25, -.16), (.25, -.55), (1.1, 0), (.25, .55), (.25, .16), (-1.0, .16))][::1 if s > 0 else -1], m)


def barn():                   # roof to -X carries the name of the town, to be read from the road
    k = Kit(); D, L, H, R = 5.5, 12, 4.2, 3.3; k.box((0, 0, H / 2 - .4), (2 * D, 2 * L, H + .8), 'BarnWood')
    for s in (-1, 1): k.prism([(s * (D + .5), H - .30), (s * (D + .5), H - .20), (0, H + R + .10), (0, H + R)], -L - .5, L + .5, 'BarnRoof'); k.prism([(-D, H), (D, H), (0, H + R)], s * (L - .02), s * L, 'BarnWood')
    for i in range(62): y = -L + (i + .5) * 2 * L / 62; [k.box((s * (D + .02), y, H / 2 - .05), (.05, .34, H - .1), 'BarnWood') for s in (-1, 1)]
    for s in (-1, 1): k.box((0, s * (L + .04), 1.75), (3.6, .1, 3.5), 'Shutter'); k.box((0, s * (L + .10), 1.75), (.14, .06, 3.5), 'Trim'); k.box((0, s * (L + .10), 3.5), (3.8, .06, .16), 'Trim'); k.box((0, s * (L + .10), 1.75), (4.4, .05, .13), 'Trim', Matrix.Rotation(.77, 4, 'Y')); k.box((0, s * (L + .10), 1.75), (4.4, .05, .13), 'Trim', Matrix.Rotation(-.77, 4, 'Y'))
    for y in (-8.5, -5, 5, 8.5): window(k, (-D - .04, y, 2.2), .9, .9, (-1, 0, 0), (0, -1, 0), 'Shutter', (2, 2))
    k.box((-D - .04, 0, 1.75), (.1, 3.6, 3.5), 'Shutter'); k.box((-D - .10, 0, 3.5), (.06, 3.8, .16), 'Trim')
    k.box((0, 0, H + R + .5), (1.1, 1.3, 1.1), 'BarnWood'); k.lathe([(1.05, 0), (.002, .9)], 'BarnRoof', (0, 0, H + R + 1.05), 'Z', 4); slope = math.atan2(R + .3, D + .5); X = V((0, -1, 0)); Y = V((cos(slope), 0, sin(slope))); N = X.cross(Y); mid = V((-(D + .5) / 2, 0, (H - .2 + H + R + .1) / 2)) + N * .03; P = Matrix((X, Y, N)).transposed().to_4x4(); P.translation = mid
    k.text('UPTOWN', 3.1, 'Lettering', P @ Matrix.Translation((0, .1, 0)))
    for s in (-1, 1): arrow(k, s * 9.1, 1.0, 1.75 * s, P); k.text('20 MIN', 1.25, 'Lettering', P @ Matrix.Translation((s * 9.0, -1.0, 0)))
    return k.done('Barn')


def tree(name, h, crown, leaf, seed, dens):
    random.seed(seed); k = Kit(); tips = []
    def grow(p, d, L, r, lv):
        q = [p]; rr = [r]
        for i in range(4): d = (d + V((random.gauss(0, .13), random.gauss(0, .13), .06 + .05 * lv))).normalized(); p = p + d * L / 4; q.append(p); rr.append(r * (1 - .13 * (i + 1)))
        k.tube(q, rr, 'Bark', 8 if lv == 0 else 5)
        if lv >= 2: tips.append(p); return
        for i in range(5 if lv == 0 else 4): a = i * 2.4 + random.random(); e = (d * .55 + V((cos(a), sin(a), .15)) * .9).normalized(); grow(q[-1] if i < 3 else q[-2], e, L * (.50 if lv == 0 else .62), rr[-1] * .55, lv + 1)
        tips.append(p)
    grow(V((0, 0, -.3)), V((0, 0, 1)), h * .42, h * .030, 0); c = V((0, 0, h * .64)); cl = []
    for i in range(26): a = random.random() * 2 * pi; z = random.uniform(-1, 1); rr = random.random() ** .35 * .82; s = math.sqrt(1 - z * z); cl.append(c + V((cos(a) * s * crown[0], sin(a) * s * crown[0], z * crown[1])) * rr)
    cl += [t for t in tips if t.z > h * .4][:14]; norms = {}
    for p in cl:
        R = crown[0] * random.uniform(.30, .46)
        for i in range(dens):
            a = random.random() * 2 * pi; z = random.uniform(-.75, 1); s = math.sqrt(max(0, 1 - z * z)); n = V((cos(a) * s, sin(a) * s, z)); q = p + V((n.x * R, n.y * R, n.z * R * .8)) * random.uniform(.72, 1.05); n2 = (n + V((random.gauss(0, .45), random.gauss(0, .45), random.gauss(0, .45)))).normalized(); t = n2.cross(V((random.random() - .5, random.random() - .5, .3))).normalized(); b = n2.cross(t); e = random.uniform(.13, .25) * (h / 9) ** .5
            f = k.face([k.v(q - t * e), k.v(q - b * e * .62 + n2 * e * .12), k.v(q + t * e), k.v(q + b * e * .62 + n2 * e * .12)], leaf)
            for v in f.verts: norms[v] = ((q - c).normalized() * .6 + n * .6 + V((0, 0, .15))).normalized()
    k.bm.verts.index_update(); tab = {v.index: n for v, n in norms.items()}
    def post(o): me = o.data; me.normals_split_custom_set([tab.get(l.vertex_index) or me.vertices[l.vertex_index].normal for l in me.loops])          # crown shades like one volume
    return k.done(name, 0, 180, post)


def bush():
    random.seed(4); k = Kit(); norms = {}
    for i in range(620): a = random.random() * 2 * pi; z = random.uniform(-.1, 1); s = math.sqrt(1 - z * z); n = V((cos(a) * s, sin(a) * s, z)); r = .8 + .35 * noise.noise(n * 2.2); q = V((n.x * .85 * r, n.y * .85 * r, .10 + n.z * 1.15 * r)); n2 = (n + V((random.gauss(0, .5), random.gauss(0, .5), random.gauss(0, .5)))).normalized(); t = n2.cross(V((random.random() - .5, random.random(), .4))).normalized(); b = n2.cross(t); e = random.uniform(.08, .16); f = k.face([k.v(q - t * e), k.v(q - b * e * .6), k.v(q + t * e), k.v(q + b * e * .6)], 'LeafBush'); norms.update({v: n for v in f.verts})
    k.bm.verts.index_update(); tab = {v.index: n for v, n in norms.items()}
    return k.done('Bush', 0, 180, lambda o: o.data.normals_split_custom_set([tab[l.vertex_index] for l in o.data.loops]))


def grass():
    random.seed(8); k = Kit()
    for i in range(15):
        a = random.random() * 2 * pi; r = random.random() * .22; p = V((cos(a) * r, sin(a) * r, 0)); h = random.uniform(.22, .52); d = V((random.gauss(0, 1), random.gauss(0, 1), 0)).normalized(); s = d.cross(V((0, 0, 1))) * .011; b = random.uniform(.10, .5) * h; L = [k.v(p - s), k.v(p + s)]
        for t in (.45, .8): q = p + V((0, 0, h * t)) + d * b * t * t; w = 1 - t * .6; N = [k.v(q - s * w), k.v(q + s * w)]; k.face([L[0], L[1], N[1], N[0]], 'Blade'); L = N
        k.face([L[0], L[1], k.v(p + V((0, 0, h * .97)) + d * b)], 'Blade')
    return k.done('Grass', 0, 180, lambda o: o.data.normals_split_custom_set([(0, 0, 1)] * len(o.data.loops)))


def rock():
    k = Kit(); k.ball((0, 0, .3), 1, 'Rock', 4); 
    for v in k.bm.verts:
        n = v.co.normalized(); d = 1e9
        for i in range(17): random.seed(i); p = V((random.gauss(0, 1), random.gauss(0, 1), random.gauss(0, 1))).normalized(); d = min(d, random.uniform(.72, 1.05) / max(.05, n.dot(p)))
        v.co = V((n.x * 1.15, n.y * .9, n.z * .8)) * (min(d, 1.35) + .07 * noise.noise(n * 5)) + V((0, 0, .25))
    return k.done('Rock', 0, 28)


def hay():
    k = Kit(); R, W = .85, .62; random.seed(2); prof = [(.002, -W), (R * .5, -W * 1.02), (R * .9, -W), (R, -W * .9)] + [(R * (1 + .018 * sin(i * 2.6)), -W * .9 + i * W * .1) for i in range(1, 18)] + [(R, W * .9), (R * .9, W), (R * .5, W * 1.02), (.002, W)]; k.lathe(prof, 'Hay', n=40)
    for s in (-1, 1): k.tube([(cos(i * .42) * (.05 + i * .0105), s * (W + .005), sin(i * .42) * (.05 + i * .0105)) for i in range(72)], .014, 'Hay', 4)
    for i in range(420): a = random.random() * 2 * pi; y = random.uniform(-W, W); p = V((cos(a) * R, y, sin(a) * R)); d = V((-sin(a), random.gauss(0, .5), cos(a))).normalized(); n = V((cos(a), 0, sin(a))); k.poly([p, p + d * .02 + n * .003, p + d * random.uniform(.08, .2) + n * random.uniform(.02, .07)], 'Hay')
    return k.done('Hay', 0, 50)


def fence():
    random.seed(6); k = Kit()
    for x in (-1.5, 0): k.tube([(x, 0, -.4), (x + .02, .01, .6), (x + .03, .03, 1.22)], [.075, .07, .06], 'Wood', 7)
    for z in (.38, .74, 1.08): k.tube([(-1.62, .06, z), (-.7, .07, z + .02), (.1, .06, z - .025), (.9, .07, z + .015), (1.62, .06, z)], [.045, .05, .042, .05, .04], 'Wood', 6)
    return k.done('Fence')


def tower():
    k = Kit()
    for s in (-1, 1):
        for t in (-1, 1): k.tube([(s * 1.9, t * 1.9, -.4), (s * 1.3, t * 1.3, 8)], .10, 'Steel', 8)
        for z in (0, 3.2): a, b = 1.9 - z * .075, 1.9 - (z + 3.2) * .075; [k.tube(q, .035, 'Steel', 5) for q in ([(s * a, -a, z), (s * b, b, z + 3.2)], [(s * a, a, z), (s * b, -b, z + 3.2)], [(-a, s * a, z), (b, s * b, z + 3.2)], [(a, s * a, z), (-b, s * b, z + 3.2)], [(s * b, -b, z + 3.2), (s * b, b, z + 3.2)], [(-b, s * b, z + 3.2), (b, s * b, z + 3.2)])]
    k.lathe([(.002, 7.9), (2.2, 8), (2.3, 8.05), (2.3, 10.6), (2.38, 10.65), (.002, 12.0)], 'Steel', n=32, axis='Z')
    for z in (8.6, 9.4, 10.2): k.lathe([(2.31, z), (2.35, z + .03), (2.31, z + .06)], 'Black', n=32, axis='Z')
    k.tube([(0, 0, 0), (0, 0, 8)], .12, 'Steel'); k.tube([(2.36, 0, 0), (2.36, 0, 11)], .03, 'Steel', 5); return k.done('Tower')


def pole():
    k = Kit(); k.tube([(0, 0, -.8), (.02, 0, 4), (.05, .02, 7.6)], [.14, .12, .09], 'Wood', 9); k.box((.05, 0, 7.05), (.10, 2.1, .12), 'Wood')
    for y in (-.95, -.45, .45, .95): k.lathe([(.03, 0), (.055, .04), (.03, .08), (.05, .12), (.002, .16)], 'Trim', (.05, y, 7.1), 'Z', 8)
    return k.done('Pole')


def wanted():
    k = Kit(); [k.box((0, y, 1.5), (.14, .14, 3.4), 'Wood') for y in (-1.8, 1.8)]; k.box((0, 0, 2.3), (.08, 4.6, 1.9), 'Lettering')
    for z in (1.33, 3.27): k.box((0, 0, z), (.13, 4.75, .10), 'SignInk')
    for y in (-2.33, 2.33): k.box((0, y, 2.3), (.13, .10, 2.0), 'SignInk')
    for s in (-1, 1): X, Y = V((0, s, 0)), V((0, 0, 1)); P = Matrix((X, Y, X.cross(Y))).transposed().to_4x4(); P.translation = V((s * .05, 0, 2.3)); k.text('HOUSE WANTED', .56, 'SignInk', P @ Matrix.Translation((0, .42, 0))); k.text('$500,000', .80, 'SignInk', P @ Matrix.Translation((0, -.36, 0)))
    return k.done('Wanted')


def car():
    k = Kit(); k.rings([sq(-2.0, .55, .42, .80, 2.6), sq(-1.85, .74, .36, .92, 3), sq(-1.2, .80, .34, 1.02, 3.4), sq(0, .82, .34, 1.0, 3.6), sq(.8, .78, .34, 1.0, 3.4), sq(1.5, .62, .36, .94, 3), sq(1.85, .50, .42, .84, 2.6)], 'CarPaint'); k.rings([sq(-1.45, .52, .86, 1.10, 3), sq(-.95, .66, .86, 1.42, 3.4), sq(-.3, .69, .86, 1.52, 3.6), sq(.25, .67, .86, 1.47, 3.6), sq(.75, .60, .86, 1.02, 3)], 'CarPaint')
    for s in (-1, 1):
        k.prism([(-1.0, 1.06), (-.30, 1.04), (-.30, 1.38), (-.80, 1.33)], s * .655, s * .705, 'Glass'); k.prism([(-.22, 1.04), (.50, 1.04), (.24, 1.36), (-.22, 1.39)], s * .66, s * .705, 'Glass'); k.lathe([(.001, .08), (.10, .06), (.115, .03), (.09, -.12), (.002, -.18)], 'LampFront', (1.72, s * .56, .80), 'X', 16); k.box((-1.99, s * .45, .72), (.05, .12, .10), 'LampRear')
        for x in (1.22, -1.22): fender(k, x, s * .74, .40, .17, 'CarPaint', -5, 185); k.M = Matrix.Translation((x, s * .74, .33)) @ Matrix.Diagonal((.64, .64 * s, .64, 1)); k.lathe([(.30, -.11), (.43, -.13), (.50, -.10), (.515, 0), (.50, .10), (.43, .13), (.30, .11)], 'Rubber', n=24); k.lathe([(.31, .10), (.26, .05), (.12, .10), (.002, .12)], 'Rim', n=20); k.M = Matrix()
    k.prism([(.40, 1.05), (.735, 1.05), (.40, 1.42), (.36, 1.42)], -.52, .52, 'Glass'); k.prism([(-1.36, 1.08), (-1.2, 1.08), (-1.0, 1.36), (-1.05, 1.36)], -.45, .45, 'Glass'); k.box((1.93, 0, .45), (.07, 1.45, .10), 'Chrome'); k.box((-2.06, 0, .45), (.07, 1.4, .10), 'Chrome')
    for i in range(6): k.box((1.86, 0, .54 + i * .05), (.05, .5, .016), 'Chrome')
    k.box((0, 0, .32), (3.0, 1.2, .14), 'Black'); return k.done('Car', 0, 35)


def run():
    bpy.ops.wm.read_factory_settings(use_empty=True); random.seed(1)
    objs = [truck(), wheel(), hauler(), big_house(), straps(), cow(), townhouse('HouseA', 9, 9, 2, 'PlasterA', 3.6, 1, 'Shutter'), townhouse('HouseB', 7.4, 9.6, 3, 'PlasterB', 3.9, 7, None), townhouse('HouseC', 10.2, 8.4, 2, 'PlasterC', 3.2, 12, 'Shutter'), church(), barn(), tree('TreeA', 9, (3.4, 2.7), 'LeafA', 3, 62), tree('TreeB', 12, (2.7, 4.2), 'LeafB', 11, 56), bush(), grass(), rock(), hay(), fence(), tower(), pole(), wanted(), car()]
    import addon_utils; addon_utils.enable('io_scene_fbx')
    for o in objs:
        bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o; o.data.calc_loop_triangles()
        bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, o.name + '.fbx'), use_selection=True, object_types={'MESH'}, mesh_smooth_type='OFF', add_leaf_bones=False, bake_anim=False, use_tspace=False, path_mode='STRIP')
        b = [V(c) for c in o.bound_box]; print(f"{o.name:16s} {len(o.data.loop_triangles):6d} tris  size {[round(max(p[i] for p in b) - min(p[i] for p in b), 2) for i in range(3)]}  z0 {min(p[2] for p in b):.2f}")
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, 'uptown_assets.blend'), compress=True)


if __name__ == '__main__': run()
