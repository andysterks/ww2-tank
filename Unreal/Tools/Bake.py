"""Create project assets with UnrealEditor-Cmd -run=pythonscript.
All generated packages are deliberately confined to /Game/Patrol.
"""
from pathlib import Path
import time
import unreal as ue

FOLDER = "/Game/Patrol"
source = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / "Intermediate/Import"
editor = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
tools = ue.AssetToolsHelpers.get_asset_tools()
edit = ue.MaterialEditingLibrary
mp = ue.MaterialProperty
if not editor.does_directory_exist(FOLDER):
    editor.make_directory(FOLDER)


def asset(name):
    result = editor.load_asset(FOLDER + "/" + name)
    if not result:
        raise RuntimeError(f"Missing {name}")
    return result


def save(obj):
    for wait in (0, .2, .7, 1.3):
        time.sleep(wait)
        if editor.save_loaded_asset(obj, only_if_is_dirty=False):
            return
    raise RuntimeError(f"Cannot save {obj.get_path_name()}")


def import_files():
    tasks = []
    for path in sorted(source.glob("*")):
        if path.suffix not in (".wav", ".png"):
            continue
        task = ue.AssetImportTask()
        for key, value in dict(filename=str(path), destination_path=FOLDER, automated=True,
                               save=False, replace_existing=True, replace_existing_settings=True).items():
            task.set_editor_property(key, value)
        tasks.append(task)
    if len(tasks) != 41:
        raise RuntimeError(f"Run Tools/Prepare.py first, found {len(tasks)} assets at {source}")
    tools.import_asset_tasks(tasks)
    # Let the importer close its file handles before writing the final packages.
    time.sleep(.6)
    for name in ("medium", "tracks", "servo", "birds", "wind"):
        sound = asset("S_" + name)
        sound.set_editor_property("looping", True)
    for name in ("Needles", "Grass", "Leaves", "Smoke"):
        tex = asset("T_" + name)
        tex.set_editor_property("address_x",ue.TextureAddress.TA_CLAMP)
        tex.set_editor_property("address_y",ue.TextureAddress.TA_CLAMP)
    for name in ("Periscopic", "Cupola"):
        tex = asset("T_" + name)
        tex.set_editor_property("lod_group",ue.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("never_stream",True)
        tex.set_editor_property("compression_settings",ue.TextureCompressionSettings.TC_EDITOR_ICON)
    for path in sorted(source.glob("*")):
        if path.suffix in (".wav", ".png"):
            save(asset(path.stem))


def material(name, texture=None, intensity=1., roughness=.82, cut=False, fx=False, glow=False):
    path = FOLDER + "/" + name
    if editor.does_asset_exist(path):
        mat = asset(name)
        edit.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, FOLDER, ue.Material, ue.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_ADDITIVE if glow else
                            ue.BlendMode.BLEND_TRANSLUCENT if fx else
                            ue.BlendMode.BLEND_MASKED if cut else ue.BlendMode.BLEND_OPAQUE)
    if glow or fx:
        mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    if cut:
        mat.set_editor_property("opacity_mask_clip_value", .37)
        foliage = next(getattr(ue.MaterialShadingModel, key) for key in dir(ue.MaterialShadingModel)
                       if key.replace("_","") == "MSMTWOSIDEDFOLIAGE")
        mat.set_editor_property("shading_model", foliage)

    def expr(kind, x, y, **kwargs):
        node = edit.create_material_expression(mat, kind, x, y)
        for key, value in kwargs.items():
            node.set_editor_property(key, value)
        return node

    def connect(a, out, b, pin):
        if not edit.connect_material_expressions(a, out, b, pin):
            raise RuntimeError("Could not connect " + a.get_name() + " to " + pin)

    def output(node, pin, prop):
        if not edit.connect_material_property(node, pin, prop):
            raise RuntimeError("Could not connect output of " + node.get_name())

    vertex = expr(ue.MaterialExpressionVertexColor, -1120, -250)
    color = vertex
    if texture:
        tex = expr(ue.MaterialExpressionTextureSample, -1120, 70, texture=asset("T_" + texture))
        product = expr(ue.MaterialExpressionMultiply, -720, 0)
        connect(color, "", product, "A")
        connect(tex, "RGB", product, "B")
        color = product
        if cut:
            output(tex,"A",mp.MP_OPACITY_MASK)
        if fx:
            opacity = expr(ue.MaterialExpressionMultiply,-490,360)
            connect(tex,"A",opacity,"A")
            connect(vertex,"A",opacity,"B")
            output(opacity,"",mp.MP_OPACITY)
    gain = expr(ue.MaterialExpressionMultiply, -360, -70, const_b=float(intensity))
    connect(color,"",gain,"A")
    output(gain,"",mp.MP_EMISSIVE_COLOR if glow or fx else mp.MP_BASE_COLOR)
    if cut:
        # Backlit foliage transmits light. The varying offset uses absolute
        # centimetres and UV height so neighbouring blades sway together,
        # while their roots stay planted.
        transmit = expr(ue.MaterialExpressionMultiply, -350, 415, const_b=.62)
        connect(color, "", transmit, "A")
        output(transmit, "", mp.MP_SUBSURFACE_COLOR)
        world = expr(ue.MaterialExpressionWorldPosition,-1750,765)
        axis = expr(ue.MaterialExpressionConstant3Vector,-1750,980,
                    constant=ue.LinearColor(.00054,.00024,.00009,1.))
        dot = expr(ue.MaterialExpressionDotProduct,-1520,780)
        connect(world,"",dot,"A")
        connect(axis,"",dot,"B")
        seconds = expr(ue.MaterialExpressionTime,-1760,1270)
        speed = expr(ue.MaterialExpressionMultiply,-1510,1240,
                     const_b=.36 if texture=="Grass" else .23)
        connect(seconds,"",speed,"A")
        phase = expr(ue.MaterialExpressionAdd,-1230,850)
        connect(dot,"",phase,"A")
        connect(speed,"",phase,"B")
        wave = expr(ue.MaterialExpressionSine,-1000,815)
        connect(phase,"",wave,"")
        uv = expr(ue.MaterialExpressionTextureCoordinate,-1470,1580)
        mask = expr(ue.MaterialExpressionComponentMask,-1220,1560,r=False,g=True,b=False,a=False)
        connect(uv,"",mask,"")
        amount = expr(ue.MaterialExpressionOneMinus,-962,1520)
        connect(mask,"",amount,"")
        gust = expr(ue.MaterialExpressionMultiply,-755,1010)
        connect(amount,"",gust,"A")
        connect(wave,"",gust,"B")
        vec = expr(ue.MaterialExpressionConstant3Vector,-734,1260,
                   constant=ue.LinearColor(2.6 if texture=="Grass" else 4.8,1.7,.55,1.))
        offset = expr(ue.MaterialExpressionMultiply,-346,965)
        connect(gust,"",offset,"A")
        connect(vec,"",offset,"B")
        output(offset,"",mp.MP_WORLD_POSITION_OFFSET)
    if not glow and not fx:
        value = expr(ue.MaterialExpressionConstant, -360, 130, r=float(roughness))
        output(value,"",mp.MP_ROUGHNESS)
    # Finish graph edits with PostEditChange. Shader compilation belongs to
    # the editor preview and the platform cook. A null-RHI import needs no GPU.
    mat.set_editor_property("used_with_instanced_static_meshes", name in
                            ("M_Paint","M_Bark","M_Solid","M_Needles","M_Grass","M_Leaves"))
    mat.set_editor_property("two_sided", cut or fx)
    save(mat)


def suppression():
    # Keep the crosshair clear. A small radial sample kernel increases
    # with distance from the centre of the view. Disabled in normal play.
    name = "M_Suppression"
    if editor.does_asset_exist(FOLDER + "/" + name):
        mat = asset(name)
        edit.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, FOLDER, ue.Material, ue.MaterialFactoryNew())
    mat.set_editor_property("material_domain", ue.MaterialDomain.MD_POST_PROCESS)

    def node(cls, x, y, **props):
        n = edit.create_material_expression(mat, cls, x, y)
        for attr, value in props.items():
            n.set_editor_property(attr, value)
        return n

    def link(a, b, pin="", out=""):
        if not edit.connect_material_expressions(a, out, b, pin):
            raise RuntimeError("Missing pin " + pin + " on " + b.get_name())

    uv = node(ue.MaterialExpressionScreenPosition, -1990, 120)
    delta = node(ue.MaterialExpressionSubtract, -1760, 270, const_b=.5)
    link(uv, delta, "A")
    force = node(ue.MaterialExpressionScalarParameter, -1880, 520, parameter_name="Pressure", default_value=0.)
    width = node(ue.MaterialExpressionMultiply, -1460, 280)
    link(delta, width, "A")
    link(force, width, "B")
    color = None
    texture_id = next(getattr(ue.SceneTextureId, key) for key in dir(ue.SceneTextureId)
                      if key.replace("_", "") == "PPIPOSTPROCESSINPUT0")
    for i in range(9):
        y = i * 270
        tap = node(ue.MaterialExpressionSceneTexture, -650, y, scene_texture_id=texture_id, filtered=True)
        if i != 4:
            shift = node(ue.MaterialExpressionMultiply, -1150, y, const_b=(i-4)*.0039)
            link(width, shift, "A")
            pos = node(ue.MaterialExpressionAdd, -900, y)
            link(uv, pos, "A")
            link(shift, pos, "B")
            link(pos, tap)
        if color is None:
            color = tap
        else:
            add = node(ue.MaterialExpressionAdd, -350+110*i, y)
            link(color, add, "A")
            link(tap, add, "B")
            color = add
    norm = node(ue.MaterialExpressionMultiply, 800, 980, const_b=1./9.)
    link(color, norm, "A")
    rgb = node(ue.MaterialExpressionComponentMask, 1030, 980, r=True, g=True, b=True, a=False)
    link(norm, rgb)
    if not edit.connect_material_property(rgb, "", mp.MP_EMISSIVE_COLOR):
        raise RuntimeError("Unable to connect suppression blur")
    save(mat)


import_files()
material("M_Paint", "Patina", 1.06, .68)
material("M_Floor", "Earth", 1.55)
material("M_Bark", "Patina", 1.19)
for leaf in ("Needles","Grass","Leaves"):
    material("M_" + leaf, leaf, 1.22, cut=True)
material("M_Smoke","Smoke", .91, fx=True)
material("M_Flash", "Smoke", intensity=6.5, glow=True, fx=True)
material("M_Solid")
suppression()
ue.log("FOREST_PATROL_BAKE_OK")
