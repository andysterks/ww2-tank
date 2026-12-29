"""Bake the local, depth-clipped fire volume. No external artwork or plug-ins."""
from pathlib import Path
import random
import struct
import zlib

import unreal as ue

folder = "/Game/Patrol"
assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
tools = ue.AssetToolsHelpers.get_asset_tools()
edit = ue.MaterialEditingLibrary


def lookup():
    # Two scalar 3D fields, each packed in a 2D texture. Adjacent channels
    # contain adjacent Z slices. Texture filtering handles X and Y.
    randoms = random.Random(19441224)
    layers = randoms.randbytes(65536), randoms.randbytes(65536)
    data = bytearray()
    for y in range(256):
        data.append(0)
        for x in range(256):
            first = y * 256 + x
            second = ((y+17) % 256) * 256 + (x+37) % 256
            for layer in layers:
                data.extend((layer[first], layer[second]))

    def chunk(name, body):
        return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name+body))

    png = (b"\x89PNG\r\n\x1a\n" +
           chunk(b"IHDR", struct.pack(">IIBBBBB", 256, 256, 8, 6, 0, 0, 0)) +
           chunk(b"IDAT", zlib.compress(data)) + chunk(b"IEND", b""))
    project = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
    source = project / "Intermediate" / "T_Eddies.png"
    key = folder + "/" + source.stem
    if not (assets.does_asset_exist(key) and source.exists() and source.read_bytes() == png):
        source.write_bytes(png)
        task = ue.AssetImportTask()
        for prop, value in dict(filename=str(source), destination_path=folder, automated=True,
                                save=False, replace_existing=True, replace_existing_settings=True).items():
            task.set_editor_property(prop, value)
        tools.import_asset_tasks([task])

    tex = assets.load_asset(key)
    tex.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("mip_gen_settings", ue.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property("never_stream", True)
    tex.set_editor_property("filter", ue.TextureFilter.TF_BILINEAR)
    tex.set_editor_property("address_x", ue.TextureAddress.TA_WRAP)
    tex.set_editor_property("address_y", ue.TextureAddress.TA_WRAP)
    if not assets.save_loaded_asset(tex, only_if_is_dirty=False):
        raise RuntimeError("Failed to save fire noise")
    return tex


def volume():
    tex = lookup()
    name = "M_Fire"
    if assets.does_asset_exist(folder + "/" + name):
        mat = assets.load_asset(folder + "/" + name)
        edit.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_ALPHA_COMPOSITE)
    mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    # Rasterize exit faces only. The shader stops at scene depth, even when
    # the camera or the hatch rim is inside the bounds.
    mat.set_editor_property("disable_depth_test", True)
    mat.set_editor_property("two_sided", False)

    def node(kind, x, y, **settings):
        obj = edit.create_material_expression(mat, kind, x, y)
        for prop, value in settings.items():
            obj.set_editor_property(prop, value)
        return obj

    def link(a, b, pin):
        if not edit.connect_material_expressions(a, "", b, pin):
            raise RuntimeError("Fire graph input " + pin)

    inputs = {
        "Eddies": node(ue.MaterialExpressionTextureObject, -1150, -440, texture=tex,
                       sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR),
        "ToEye": node(ue.MaterialExpressionCameraVectorWS, -1150, -125),
        "OpaqueDepth": node(ue.MaterialExpressionSceneDepth, -1150, 25)
    }
    for index, key in enumerate(("EyeMetres", "VentAxis", "Travel", "FireClock", "Bounds", "Fuel")):
        inputs[key] = node(ue.MaterialExpressionVectorParameter, -1150, 200 + index*225,
                           parameter_name=key, default_value=ue.LinearColor(0., 0., 1., 1.))
    pins = []
    for key in inputs:
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", key)
        pins.append(pin)
    script = Path(__file__).with_name("Fire.ush").read_text(encoding="utf-8")
    march = node(ue.MaterialExpressionCustom, -680, 0, description="Tank fire",
                 output_type=ue.CustomMaterialOutputType.CMOT_FLOAT4, inputs=pins, code=script)
    for key, upstream in inputs.items():
        link(upstream, march, key)

    for rgb, prop in ((True, ue.MaterialProperty.MP_EMISSIVE_COLOR), (False, ue.MaterialProperty.MP_OPACITY)):
        select = node(ue.MaterialExpressionComponentMask, -330, 40 if rgb else 310,
                      r=rgb, g=rgb, b=rgb, a=not rgb)
        link(march, select, "")
        if not edit.connect_material_property(select, "", prop):
            raise RuntimeError("Fire graph output")
    if not assets.save_loaded_asset(mat, only_if_is_dirty=False):
        raise RuntimeError("Failed to save fire material")


volume()
ue.log("PATROL_FIRE_BAKE_OK")
