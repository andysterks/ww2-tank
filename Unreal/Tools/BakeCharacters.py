"""Bake the two authored GLB files into native skinned meshes for the game.
The mesh and its skeleton stay together under /Game/Patrol/Characters.
"""
from pathlib import Path
import sys
import time
import unreal as ue

FOLDER = "/Game/Patrol/Characters"
SOURCE = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / "Design" / "Characters"
sys.path.insert(0, str(SOURCE.parents[1] / "Tools"))
from SeparateRig import separate
editor = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
rigs = ue.get_editor_subsystem(ue.SkeletalMeshEditorSubsystem)
tools = ue.AssetToolsHelpers.get_asset_tools()
edit = ue.MaterialEditingLibrary
mp = ue.MaterialProperty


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


def import_file(name):
    task = ue.AssetImportTask()
    task.filename = str(SOURCE / name)
    task.destination_path = FOLDER
    task.automated = True
    task.replace_existing = True
    task.replace_existing_settings = True
    tools.import_asset_tasks([task])
    return task.get_objects()


def paint(name, texture, gain, roughness, metallic, specular, glow=0.):
    tag = "M_" + name
    if editor.does_asset_exist(FOLDER + "/" + tag):
        obj = asset(tag)
        edit.delete_all_material_expressions(obj)
    else:
        obj = tools.create_asset(tag, FOLDER, ue.Material, ue.MaterialFactoryNew())
    obj.set_editor_property("used_with_skeletal_mesh", True)

    def node(kind, **properties):
        expr = edit.create_material_expression(obj, kind)
        for prop, value in properties.items():
            expr.set_editor_property(prop, value)
        return expr

    def output(n, prop):
        if not edit.connect_material_property(n, "", prop):
            raise ValueError(str(prop))

    def multiply(a, b=None, constant=1.):
        result = node(ue.MaterialExpressionMultiply, const_b=constant)
        if not edit.connect_material_expressions(a, "", result, "A"):
            raise ValueError("Vertex colour")
        if b and not edit.connect_material_expressions(b, "RGB", result, "B"):
            raise ValueError("Surface colour")
        return result

    colour = node(ue.MaterialExpressionVertexColor)
    if texture:
        tex = editor.load_asset("/Game/Patrol/T_Patina") if texture == "Patina" else asset("T_" + texture)
        colour = multiply(colour, node(ue.MaterialExpressionTextureSample, texture=tex))
    colour = multiply(colour, constant=gain)
    output(colour, mp.MP_BASE_COLOR)
    for prop, value in ((mp.MP_ROUGHNESS, roughness), (mp.MP_METALLIC, metallic), (mp.MP_SPECULAR, specular)):
        output(node(ue.MaterialExpressionConstant, r=value), prop)
    if glow:
        output(multiply(colour, constant=glow), mp.MP_EMISSIVE_COLOR)
    edit.layout_material_expressions(obj)
    save(obj)


def surfaces():
    for name in ("T_Otto", "T_Jack", "T_Weft", "T_Grain"):
        import_file(name + ".png")
        tex = asset(name)
        tex.set_editor_property("never_stream", True)
        if name in ("T_Otto", "T_Jack"):
            tex.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_BC7)
        save(tex)
    paint("Cloth", "Weft", 1.45, .875, 0., .23)
    paint("Duck", "Weft", 1.42, .735, 0., .27)
    paint("Hide", "Grain", 1.34, .557, 0., .31)
    paint("Iron", "Patina", 1.53, .45, .48, .39)
    paint("Coat", "Patina", 1.43, .638, .139, .36)
    paint("Brass", "Patina", 1.56, .43, .586, .47)
    paint("Glass", "", 1.09, .19, .34, .56, .042)
    paint("Eye", "", 1.08, .245, 0., .315, .07)
    paint("Jack", "Jack", 1., .657, 0., .235, .047)
    paint("Otto", "Otto", 1., .657, 0., .235, .047)
    paint("Rubber", "Grain", 1.31, .77, 0., .285)
    paint("Stitch", "", 1., .838, 0., .2)


def build_mesh(path):
    name = path.stem
    mesh = next(item for item in import_file(path) if isinstance(item, ue.SkeletalMesh))
    if mesh.get_name() != name:
        raise RuntimeError(f"Unexpected imported name for {name}")
    skeleton = mesh.get_editor_property("skeleton")
    bones = {str(b) for b in skeleton.get_reference_pose().get_bone_names()}
    required = {"Base", "Spine", "Blink", "Head", "HandL", "HandR", "BootL", "BootR"}
    required.update({"Neck", "FingerL43", "FingerR43"} if name.startswith("SK_Commander") else {"Weapon", "Rig"})
    if required - bones:
        raise RuntimeError(f"{name} missing bones {required - bones}")
    # Use the same surface recipes as the approved figures, including vertex tint.
    # The simulation owns collision and hit regions independently of the render skeleton.
    materials = list(mesh.materials)
    for slot in materials:
        label = str(slot.get_editor_property("imported_material_slot_name"))
        if not label.startswith("FP_"):
            raise RuntimeError(f"Unexpected material {label} in {name}")
        slot.set_editor_property("material_interface", asset("M_" + label[3:]))
    mesh.set_editor_property("materials", materials)
    for slot in mesh.materials:
        if not slot.material_interface or not slot.material_interface.get_name().startswith("M_"):
            raise RuntimeError(f"Unable to set character materials on {name}")
    mesh.set_editor_property("physics_asset", None)
    if not rigs.regenerate_lod(mesh, 4, True, False) or rigs.get_lod_count(mesh) != 4:
        raise RuntimeError(f"Cannot build distance LODs for {name}")
    save(skeleton)
    save(mesh)
    ue.log(f"PATROL_SKELETON {name} bones={len(bones)} levels=4")


if not editor.does_directory_exist(FOLDER):
    editor.make_directory(FOLDER)
surfaces()
for base in ("SK_Otto", "SK_Commander"):
    main = SOURCE / (base + ".glb")
    loose = SOURCE.parents[1] / "Intermediate" / "Patrol" / (base + "_Loose.glb")
    build_mesh(main)
    separate(main, loose)
    build_mesh(loose)
ue.log("PATROL_CHARACTERS_READY")
