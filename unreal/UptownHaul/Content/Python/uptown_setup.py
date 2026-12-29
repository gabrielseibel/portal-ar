"""Builds /Game/Uptown from the files in Art/: meshes, textures, materials, sounds, map. Safe to run again after changes.
Editor: Tools > Execute Python Script. Needs no internet.

Own assets (for example free ones from Fab): add them to the project, then name them in Content/Python/uptown_fab.json:
  { "meshes":   { "TreeA": "/Game/SomePack/Meshes/SM_Oak" },
    "surfaces": { "asphalt_02": { "diff": "/Game/SomePack/T_Road_D", "nor": "/Game/SomePack/T_Road_N", "arm": "/Game/SomePack/T_Road_ORM" } } }
and run this script again."""
import json
import os
import unreal

ART = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Art')
ROOT = '/Game/Uptown'
EAL, MEL, MP = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary, unreal.MaterialProperty
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

# name: (scan or None, width of the scan in metres, linear colour, roughness, metal). With a scan the colour is what the scan is tinted to.
SURFACES = {
    'PaintRed': (None, 1, (.40, .016, .011), .28, 0), 'CarPaint': (None, 1, (.10, .22, .40), .28, 0), 'Chrome': (None, 1, (.75, .75, .76), .14, 1), 'Steel': ('rusty_metal_02', 1, (.24, .235, .23), .8, .6),
    'Rubber': (None, 1, (.018, .018, .018), .85, 0), 'Glass': (None, 1, (.012, .016, .018), .05, 0), 'Black': (None, 1, (.012, .012, .012), .55, 0), 'Rim': (None, 1, (.55, .53, .48), .4, 0),
    'LampFront': (None, 1, (.80, .76, .64), .08, 0), 'LampRear': (None, 1, (.45, .015, .01), .2, 0), 'Wood': ('weathered_planks', 2, (.22, .15, .085), 1, 0),
    'CowWhite': (None, 1, (.66, .62, .56), .7, 0), 'CowBlack': (None, 1, (.018, .015, .013), .55, 0), 'CowPink': (None, 1, (.55, .27, .24), .5, 0), 'Horn': (None, 1, (.42, .35, .25), .45, 0),
    'Clapboard': ('painted_plaster_wall', 2, (.72, .66, .51), .8, 0), 'Trim': (None, 1, (.74, .73, .69), .5, 0), 'Shutter': (None, 1, (.028, .145, .078), .5, 0),
    'Slate': ('roof_slates_02', 2, (.085, .095, .11), 1, 0), 'Tile': ('roof_slates_02', 2, (.33, .095, .050), 1, 0), 'PlasterA': ('painted_plaster_wall', 2, (.62, .54, .41), 1, 0), 'PlasterB': ('painted_plaster_wall', 2, (.68, .64, .56), 1, 0), 'PlasterC': ('painted_plaster_wall', 2, (.55, .40, .27), 1, 0),
    'Stone': ('castle_brick_07', 2, (.36, .33, .29), 1, 0), 'StoneBlocks': ('castle_brick_07', 4, (.40, .365, .31), 1, 0), 'Brick': ('castle_brick_07', 1.4, (.30, .115, .075), 1, 0), 'Window': (None, 1, (.012, .016, .02), .06, 0),
    'BarnWood': (None, 1, (.30, .265, .225), .85, 0), 'BarnRoof': ('corrugated_iron', 1.1, (.11, .115, .125), .9, .2), 'Lettering': (None, 1, (.72, .71, .66), .7, 0), 'SignInk': (None, 1, (.03, .07, .05), .6, 0),
    'Bark': ('bark_brown_02', 1, (.12, .085, .06), 1, 0), 'Rock': ('rock_face_03', 4, (.29, .265, .225), 1, 0), 'Hay': (None, 1, (.46, .31, .10), .9, 0), 'Strap': (None, 1, (.75, .19, .025), .6, 0), 'Flower': (None, 1, (.5, .04, .05), .6, 0), 'Skin': (None, 1, (.5, .3, .2), .6, 0),
    'Asphalt': ('asphalt_02', 3, (.105, .104, .102), 1, 0), 'RoadPaint': (None, 1, (.50, .485, .43), .7, 0),
}
LEAVES = {'LeafA': (.055, .110, .022), 'LeafB': (.036, .080, .020), 'LeafBush': (.062, .102, .024), 'Blade': (.125, .160, .045)}
MESHES = ('Truck', 'Wheel', 'Hauler', 'House', 'HouseStraps', 'Cow', 'HouseA', 'HouseB', 'HouseC', 'Church', 'Barn', 'TreeA', 'TreeB', 'Bush', 'Grass', 'Rock', 'Hay', 'Fence', 'Tower', 'Pole', 'Wanted', 'Car')
SOUNDS = ('Engine', 'Wind', 'Thump', 'Moo', 'Crash', 'Creak', 'Paid')


def import_file(path, folder, name, options=None):
    task = unreal.AssetImportTask()
    task.set_editor_property('filename', path)
    task.set_editor_property('destination_path', folder)
    task.set_editor_property('destination_name', name)
    task.set_editor_property('automated', True)
    task.set_editor_property('replace_existing', True)
    task.set_editor_property('save', False)
    if options:
        task.set_editor_property('options', options)
    TOOLS.import_asset_tasks([task])
    return EAL.load_asset(f'{folder}/{name}')


def fbx_options():
    ui = unreal.FbxImportUI()
    for key, value in dict(automated_import_should_detect_type=False, import_mesh=True, import_as_skeletal=False, import_animations=False, import_materials=False, import_textures=False, mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH).items():
        ui.set_editor_property(key, value)
    data = ui.get_editor_property('static_mesh_import_data')
    for key, value in dict(combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False, normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS).items():
        data.set_editor_property(key, value)
    return ui


# ---------------------------------------------------------------------------------------- materials
class Graph:
    def __init__(self, name):
        path = f'{ROOT}/Materials/M_{name}'
        self.mat = EAL.load_asset(path) if EAL.does_asset_exist(path) else TOOLS.create_asset(f'M_{name}', f'{ROOT}/Materials', unreal.Material, unreal.MaterialFactoryNew())
        MEL.delete_all_material_expressions(self.mat)
        self.y = 0
        for flag in ('used_with_instanced_static_meshes', 'used_with_nanite', 'used_with_static_lighting'):
            try:
                self.mat.set_editor_property(flag, flag != 'used_with_static_lighting')
            except Exception:
                pass

    def node(self, cls, **props):
        self.y += 120
        n = MEL.create_material_expression(self.mat, cls, -900, self.y)
        for key, value in props.items():
            n.set_editor_property(key, value)
        return n

    def link(self, a, b, pin='', out=''):
        if not any(MEL.connect_material_expressions(a, out, b, p) for p in ((pin, 'Coordinates', '') if pin == 'UVs' else (pin,))):
            unreal.log_warning(f'Uptown: could not connect pin {pin} in {self.mat.get_name()}')
        return b

    def out(self, a, prop, pin=''):
        MEL.connect_material_property(a, pin, prop)

    def const(self, v):
        return self.node(unreal.MaterialExpressionConstant, r=v)

    def colour(self, c, name=None):
        if name:
            return self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*c, 1))
        return self.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(*c, 1))

    def mul(self, a, b, pa='', pb=''):
        n = self.node(unreal.MaterialExpressionMultiply)
        self.link(a, n, 'A', pa)
        return self.link(b, n, 'B', pb)

    def lerp(self, a, b, t, pt=''):
        n = self.node(unreal.MaterialExpressionLinearInterpolate)
        self.link(a, n, 'A')
        self.link(b, n, 'B')
        return self.link(t, n, 'Alpha', pt)

    def tex(self, asset, metres, kind):
        uv = self.node(unreal.MaterialExpressionTextureCoordinate, u_tiling=1 / metres, v_tiling=1 / metres)
        kinds = {'diff': unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, 'nor': unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, 'arm': unreal.MaterialSamplerType.SAMPLERTYPE_MASKS}
        t = self.node(unreal.MaterialExpressionTextureSample, texture=asset, sampler_type=kinds[kind])
        return self.link(uv, t, 'UVs')

    def custom(self, code, inputs, size=1):
        types = {1: unreal.CustomMaterialOutputType.CMOT_FLOAT1, 3: unreal.CustomMaterialOutputType.CMOT_FLOAT3}
        pins = []
        for key in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property('input_name', key)
            pins.append(pin)
        n = self.node(unreal.MaterialExpressionCustom, code=code, output_type=types[size], inputs=pins)
        for key, a in inputs.items():
            self.link(a, n, key)
        return n

    def grey(self, sample, average):
        """brightness of a scan around 1, so that it can shade any colour"""
        return self.custom('return clamp(dot(T, float3(.30,.59,.11)) / A, .25, 2.2);', {'T': sample, 'A': self.const(max(average, .01))})

    def where(self):
        return {'U': self.node(unreal.MaterialExpressionTextureCoordinate), 'R': self.node(unreal.MaterialExpressionPerInstanceRandom)}

    def done(self):
        MEL.recompile_material(self.mat)
        return self.mat


# U = texture coordinates in metres, R = a random number per copy. (World position is avoided: in UE5 it is a special large-number type that custom code cannot take.)
# large soft spots over every surface: nothing real has one even brightness
SPOTS = '''float3 q = float3(U, dot(U, float2(.5, .5)) + R * 37.0); float n = sin(q.x*.71+1.3*sin(q.y*.37))*sin(q.y*.63+1.1*sin(q.z*.41))*sin(q.z*.57+1.7*sin(q.x*.29));
float m = sin(q.x*3.1+2.0*sin(q.z*1.7))*sin(q.y*2.7+1.6*sin(q.x*1.3))*sin(q.z*2.3+q.y); return 1.0 + .16*n + .07*m;'''


def load_textures(own):
    found = {}
    folder = os.path.join(ART, 'textures')
    table = os.path.join(folder, 'averages.json')
    average = json.load(open(table)) if os.path.exists(table) else {}
    for slug in sorted({s[0] for s in SURFACES.values() if s[0]} | {'withered_grass'}):
        maps = {}
        for kind in ('diff', 'nor', 'arm'):
            path = os.path.join(folder, f'{slug}_{kind}.jpg')
            asset = EAL.load_asset(own[slug][kind]) if kind in own.get(slug, {}) else import_file(path, f'{ROOT}/Textures', f'T_{slug}_{kind}') if os.path.exists(path) else None
            if not asset:
                continue
            if slug not in own:
                asset.set_editor_property('srgb', kind == 'diff')
                asset.set_editor_property('compression_settings', {'diff': unreal.TextureCompressionSettings.TC_DEFAULT, 'nor': unreal.TextureCompressionSettings.TC_NORMALMAP, 'arm': unreal.TextureCompressionSettings.TC_MASKS}[kind])
                if kind == 'nor':
                    asset.set_editor_property('flip_green_channel', True)          # the scans are OpenGL style
            maps[kind] = asset
        if len(maps) == 3:
            found[slug] = (maps, average.get(slug, .2))
        else:
            unreal.log_warning(f'Uptown: no scan for {slug}, plain colour is used')
    return found


def build_materials(scans):
    made = {}
    for name, (slug, metres, colour, rough, metal) in SURFACES.items():
        g = Graph(name)
        base = g.colour(colour, 'Tint')
        moving = name in ('PaintRed', 'CarPaint', 'Chrome', 'Rubber', 'Glass', 'Rim', 'LampFront', 'LampRear', 'CowWhite', 'CowBlack', 'CowPink', 'Horn', 'Clapboard', 'Trim', 'Shutter', 'Strap', 'Black', 'Window', 'Hay')
        if not moving:
            base = g.mul(base, g.custom(SPOTS, g.where()))
        if slug in scans:
            maps, average = scans[slug]
            base = g.mul(base, g.grey(g.tex(maps['diff'], metres, 'diff'), average))
            g.out(g.tex(maps['nor'], metres, 'nor'), MP.MP_NORMAL, 'RGB')
            arm = g.tex(maps['arm'], metres, 'arm')
            g.out(g.mul(arm, g.const(rough), 'G'), MP.MP_ROUGHNESS)
            g.out(arm, MP.MP_AMBIENT_OCCLUSION, 'R')
        else:
            g.out(g.const(rough), MP.MP_ROUGHNESS)
        g.out(base, MP.MP_BASE_COLOR)
        g.out(g.const(metal), MP.MP_METALLIC)
        if name in ('PaintRed', 'CarPaint'):
            g.mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_CLEAR_COAT)
            g.out(g.const(1), MP.MP_CUSTOM_DATA0)
            g.out(g.const(.05), MP.MP_CUSTOM_DATA1)
        if name == 'LampFront':
            g.out(g.colour((3, 2.7, 2.1)), MP.MP_EMISSIVE_COLOR)
        if name == 'LampRear':
            g.out(g.colour((1.2, .05, .02)), MP.MP_EMISSIVE_COLOR)
        made[name] = g.done()

    for name, colour in LEAVES.items():
        g = Graph(name)
        g.mat.set_editor_property('two_sided', True)
        g.mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
        base = g.mul(g.colour(colour, 'Tint'), g.custom(SPOTS.replace('.16*n', '.30*n').replace('.07*m', '.16*m'), g.where()))
        g.out(base, MP.MP_BASE_COLOR)
        g.out(g.mul(base, g.colour((1.5, 1.7, .6))), MP.MP_SUBSURFACE_COLOR)
        g.out(g.const(.62), MP.MP_ROUGHNESS)
        g.out(g.const(.25), MP.MP_SPECULAR)
        g.out(g.custom('float3 q = float3(U * .4, R * 40.0); float a = sin(T*1.3+q.x+q.y*.7)+.5*sin(T*2.9+q.z*2.3+q.x*3.1); return float3(a, .6*sin(T*1.7+q.y*1.9), .5*a) * %s;' % ('1.6' if name == 'Blade' else '3.0'), {**g.where(), 'T': g.node(unreal.MaterialExpressionTime)}, 3), MP.MP_WORLD_POSITION_OFFSET)
        made[name] = g.done()

    g = Graph('Ground')                                             # colour of the fields comes with the vertices, alpha says rock
    vc = g.node(unreal.MaterialExpressionVertexColor)
    shade = g.custom(SPOTS, g.where())
    if 'withered_grass' in scans and 'rock_face_03' in scans:
        (grass, ga), (rock, ra) = scans['withered_grass'], scans['rock_face_03']
        shade = g.mul(shade, g.lerp(g.grey(g.tex(grass['diff'], 2.5, 'diff'), ga), g.grey(g.tex(rock['diff'], 6, 'diff'), ra), vc, 'A'))
        g.out(g.lerp(g.tex(grass['nor'], 2.5, 'nor'), g.tex(rock['nor'], 6, 'nor'), vc, 'A'), MP.MP_NORMAL)
    g.out(g.mul(vc, shade), MP.MP_BASE_COLOR)
    g.out(g.const(.92), MP.MP_ROUGHNESS)
    g.out(g.const(.2), MP.MP_SPECULAR)
    made['Ground'] = g.done()

    g = Graph('Planks')
    vc = g.node(unreal.MaterialExpressionVertexColor)
    shade = g.custom(SPOTS, g.where())
    if 'weathered_planks' in scans:
        maps, average = scans['weathered_planks']
        shade = g.mul(shade, g.grey(g.tex(maps['diff'], 2, 'diff'), average))
        g.out(g.tex(maps['nor'], 2, 'nor'), MP.MP_NORMAL, 'RGB')
    g.out(g.mul(vc, shade), MP.MP_BASE_COLOR)
    g.out(g.const(.9), MP.MP_ROUGHNESS)
    made['Planks'] = g.done()
    g = Graph('StoneBlocks')                                        # painted stripes at the gap come with the vertices
    vc, maps = g.node(unreal.MaterialExpressionVertexColor), scans.get('castle_brick_07')
    base = g.mul(vc, g.colour((.42, .385, .33)))
    if maps:
        base = g.mul(base, g.grey(g.tex(maps[0]['diff'], 4, 'diff'), maps[1]))
        g.out(g.tex(maps[0]['nor'], 4, 'nor'), MP.MP_NORMAL, 'RGB')
    g.out(base, MP.MP_BASE_COLOR)
    g.out(g.const(.88), MP.MP_ROUGHNESS)
    made['StoneBlocks'] = g.done()

    g = Graph('Water')
    uv, time = g.node(unreal.MaterialExpressionTextureCoordinate), g.node(unreal.MaterialExpressionTime)
    g.out(g.colour((.012, .055, .058)), MP.MP_BASE_COLOR)
    g.out(g.const(.07), MP.MP_ROUGHNESS)
    g.out(g.custom('float2 n = 0; float2 d[4] = {float2(1,.3),float2(.8,-.6),float2(.9,.8),float2(.3,1)}; float f = 1.1; for (int i = 0; i < 4; i++) { n += normalize(d[i]) * cos(dot(U, normalize(d[i])) * f + T * (1.2 + i * .7)) * .035; f *= 2.1; } return normalize(float3(n, 1));', {'U': uv, 'T': time}, 3), MP.MP_NORMAL)
    made['Water'] = g.done()

    for name, glow in (('LightTube', (90, 82, 66)), ('EndCap', (2.6, 3.0, 3.3))):
        g = Graph(name)
        g.mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
        g.mat.set_editor_property('two_sided', True)
        g.out(g.colour(glow), MP.MP_EMISSIVE_COLOR)
        made[name] = g.done()

    g = Graph('Dust')
    g.mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    g.out(g.colour((.42, .36, .28)), MP.MP_BASE_COLOR)
    g.out(g.const(1), MP.MP_ROUGHNESS)
    fade = g.node(unreal.MaterialExpressionScalarParameter, parameter_name='Fade', default_value=.15)
    view, normal = g.node(unreal.MaterialExpressionCameraVectorWS), g.node(unreal.MaterialExpressionPixelNormalWS)
    g.out(g.mul(g.custom('return pow(saturate(dot(V, N)), 2.0);', {'V': view, 'N': normal}), fade), MP.MP_OPACITY)
    made['Dust'] = g.done()
    return made


def run():
    own_file = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'uptown_fab.json')
    own = json.load(open(own_file)) if os.path.exists(own_file) else {}
    with unreal.ScopedSlowTask(4, 'Uptown Haul: building assets') as slow:
        slow.make_dialog(False)
        slow.enter_progress_frame(1, 'Textures')
        scans = load_textures(own.get('surfaces', {}))
        slow.enter_progress_frame(1, 'Materials')
        materials = build_materials(scans)
        slow.enter_progress_frame(1, 'Meshes')
        bad = []
        for name in MESHES:
            target = f'{ROOT}/Meshes/SM_{name}'
            if name in own.get('meshes', {}):
                if EAL.does_asset_exist(target):
                    EAL.delete_asset(target)
                if not EAL.duplicate_asset(own['meshes'][name], target):
                    bad.append(name)
                continue
            mesh = import_file(os.path.join(ART, 'fbx', f'SM_{name}.fbx'), f'{ROOT}/Meshes', f'SM_{name}', fbx_options())
            if not mesh:
                bad.append(name)
                continue
            for i, slot in enumerate(mesh.get_editor_property('static_materials')):
                key = str(slot.get_editor_property('material_slot_name')).replace('M_', '', 1)
                if key in materials:
                    mesh.set_material(i, materials[key])
                else:
                    unreal.log_warning(f'Uptown: SM_{name} has an unknown material {key}')
            nanite = mesh.get_editor_property('nanite_settings')          # thousands of trees and stones stay fast
            nanite.set_editor_property('enabled', True)
            try:
                nanite.set_editor_property('preserve_area', True)          # crowns keep their fullness far away
            except Exception:
                pass
            unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).set_nanite_settings(mesh, nanite, apply_changes=True)
        slow.enter_progress_frame(1, 'Sounds and map')
        for name in SOUNDS:
            sound = import_file(os.path.join(ART, 'sounds', f'S_{name}.wav'), f'{ROOT}/Sounds', f'S_{name}')
            if sound and name in ('Engine', 'Wind'):
                sound.set_editor_property('looping', True)
        EAL.save_directory(ROOT, only_if_is_dirty=False, recursive=True)
        levels, path = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem), f'{ROOT}/Maps/Uptown'
        if EAL.does_asset_exist(path):
            levels.load_level(path)
        else:
            levels.new_level(path)
            unreal.get_editor_subsystem(unreal.EditorActorSubsystem).spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, 0, 0))
            levels.save_current_level()
    unreal.log(f'Uptown: ready, press Play. {len(scans)} scans, {len(materials)} materials, {len(MESHES) - len(bad)} of {len(MESHES)} meshes' + (f', MISSING {bad}' if bad else ''))


if __name__ == '__main__':
    run()
