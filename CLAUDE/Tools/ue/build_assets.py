"""Builds every Unreal asset of the Harmony project from the files in Tools/build.

Run through Tools/BuildAssets.bat (editor Python commandlet):
    UnrealEditor-Cmd.exe Harmony.uproject -run=pythonscript -script=Tools/ue/build_assets.py

Creates
    /Game/Harmony/T_Painting, T_MaskA, T_MaskB, T_Field, T_DistA, T_DistB, T_Glow, T_WallPhoto, T_InkA, T_InkB
    /Game/Harmony/Audio/Harmony_Show, Pluck_00..07
    /Game/Harmony/M_HarmonyStage   (UI material: one Custom node that calls Shaders/HarmonyStage.ush)
"""
import os

import unreal

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
SRC_TEX = os.path.join(ROOT, "Tools", "build", "ue")
SRC_AUDIO = os.path.join(ROOT, "Tools", "build", "audio")
PKG = "/Game/Harmony"
PKG_AUDIO = "/Game/Harmony/Audio"

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log("[HarmonyBuild] " + str(msg))


def import_file(path, dest, name):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path)
    task.set_editor_property("destination_path", dest)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    asset_tools.import_asset_tasks([task])
    asset = unreal.load_asset(dest + "/" + name)
    if asset is None:
        raise RuntimeError("import failed: " + path)
    return asset


def setup_texture(name, srgb, mips):
    tex = import_file(os.path.join(SRC_TEX, name + ".png"), PKG, name)
    tex.set_editor_property("srgb", srgb)
    # Uncompressed 8-bit: this is a handful of small textures and banding/blocks would show on a wall.
    tex.set_editor_property(
        "compression_settings",
        unreal.TextureCompressionSettings.TC_EDITOR_ICON if srgb
        else unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    tex.set_editor_property(
        "mip_gen_settings",
        unreal.TextureMipGenSettings.TMGS_FROM_TEXTURE_GROUP if mips
        else unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property("never_stream", True)
    tex.set_editor_property("filter", unreal.TextureFilter.TF_TRILINEAR if mips else unreal.TextureFilter.TF_BILINEAR)
    eal.save_loaded_asset(tex, False)
    log("texture %s  %dx%d  srgb=%s" % (name, tex.blueprint_get_size_x(), tex.blueprint_get_size_y(), srgb))
    return tex


def setup_distance(name):
    """16-bit distance fields (written by make_fields.py): kept as half floats, never 8-bit."""
    tex = import_file(os.path.join(SRC_TEX, name + ".png"), PKG, name)
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_HDR)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_FROM_TEXTURE_GROUP)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property("never_stream", True)
    tex.set_editor_property("filter", unreal.TextureFilter.TF_TRILINEAR)
    eal.save_loaded_asset(tex, False)
    log("texture %s  %dx%d  16-bit distance" % (name, tex.blueprint_get_size_x(), tex.blueprint_get_size_y()))
    return tex


def setup_sound(name):
    snd = import_file(os.path.join(SRC_AUDIO, name + ".wav"), PKG_AUDIO, name)
    try:
        snd.set_editor_property("loading_behavior", unreal.SoundWaveLoadingBehavior.FORCE_INLINE)
    except Exception as exc:  # property name differs between engine versions; default is fine
        log("loading_behavior not set for %s: %s" % (name, exc))
    try:
        snd.set_editor_property("sound_group", unreal.SoundGroup.SOUNDGROUP_MUSIC)
    except Exception:
        pass
    eal.save_loaded_asset(snd, False)
    log("sound %s  %.2f s" % (name, snd.get_editor_property("duration")))
    return snd


def build_material(textures):
    path = PKG + "/M_HarmonyStage"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = asset_tools.create_asset("M_HarmonyStage", PKG, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_UI)

    custom = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -300, 0)

    vector_params = [
        # custom input, material parameter, default
        ("ViewSize", "ViewSize", (1920.0, 1080.0, 1.0 / 1920.0, 1.0 / 1080.0)),
        ("HA", "HinvA", (1.0 / 1920.0, 0.0, 0.0, 0.0)),
        ("HB", "HinvB", (0.0, 1.0 / 1080.0, 0.0, 0.0)),
        ("HC", "HinvC", (0.0, 0.0, 1.0, 0.0)),
        ("TimeA", "TimeA", (-1.0, 0.0, 1.0, 0.0)),
        ("Ctrl", "Ctrl", (0.0, 0.0, 1.0, 0.0)),
        ("SimRect", "SimRect", (1.0, 1.0, 0.0, 0.0)),
        ("Pl0", "Pluck0", (0.0, 0.0, -100.0, 0.0)),
        ("Pl1", "Pluck1", (0.0, 0.0, -100.0, 0.0)),
        ("Pl2", "Pluck2", (0.0, 0.0, -100.0, 0.0)),
        ("Pl3", "Pluck3", (0.0, 0.0, -100.0, 0.0)),
        ("HoldP", "Hold", (0.0, 0.0, 0.0, 0.0)),
    ] + [("Mk%d" % i, "Mark%d" % i, (0.0, 0.0, 0.0, 0.0)) for i in range(8)] + [
        ("ModeP", "Mode", (0.0, 1.0, 1.0, 0.0)),  # version of the show, size of the simulation texture
        ("Aux0", "Aux0", (0.0, 0.0, 0.0, 0.0)),
        ("Aux1", "Aux1", (0.0, 0.0, 0.0, 0.0)),
        ("Aux2", "Aux2", (0.0, 0.0, 0.0, 0.0)),
    ]
    texture_inputs = [
        ("TexPaint", "T_Painting", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR),
        ("TexMaskA", "T_MaskA", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR),
        ("TexMaskB", "T_MaskB", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR),
        ("TexField", "T_Field", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR),
        ("TexDistA", "T_DistA", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR),
        ("TexDistB", "T_DistB", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR),
        ("TexGlow", "T_Glow", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR),
        ("TexWall", "T_WallPhoto", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR),
        ("TexInkA", "T_InkA", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR),
        ("TexInkB", "T_InkB", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR),
        # filled every frame by the C++ simulations (falling things, the wave tank)
        ("TexSim", "T_MaskA", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, "SimTex"),
    ]

    names = ["UV"] + [v[0] for v in vector_params] + [t[0] for t in texture_inputs]
    inputs = []
    for n in names:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        inputs.append(ci)
    custom.set_editor_property("inputs", inputs)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property("include_file_paths", ["/Project/HarmonyStage.ush"])
    custom.set_editor_property("description", "HarmonyStage")
    custom.set_editor_property(
        "code",
        "return HarmonyStage(UV, ViewSize, HA.xyz, HB.xyz, HC.xyz, TimeA, Ctrl, SimRect, Pl0, Pl1, Pl2, Pl3,\n"
        "\tHoldP, Mk0, Mk1, Mk2, Mk3, Mk4, Mk5, Mk6, Mk7, ModeP, Aux0, Aux1, Aux2,\n"
        "\tTexPaint, TexPaintSampler, TexMaskA, TexMaskASampler, TexMaskB, TexMaskBSampler, TexField, TexFieldSampler,\n"
        "\tTexDistA, TexDistASampler, TexDistB, TexDistBSampler,\n"
        "\tTexGlow, TexGlowSampler, TexWall, TexWallSampler,\n"
        "\tTexInkA, TexInkASampler, TexInkB, TexInkBSampler, TexSim, TexSimSampler);")

    uv = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, -200)
    if not mel.connect_material_expressions(uv, "", custom, "UV"):
        raise RuntimeError("connect UV failed")

    y = -100
    for inp, pname, default in vector_params:
        node = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -900, y)
        node.set_editor_property("parameter_name", pname)
        node.set_editor_property("default_value", unreal.LinearColor(*default))
        if not mel.connect_material_expressions(node, "RGBA", custom, inp):
            raise RuntimeError("connect %s failed" % inp)
        y += 200

    for entry in texture_inputs:
        inp, tname, sampler = entry[:3]
        if len(entry) > 3:
            node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureObjectParameter, -900, y)
            node.set_editor_property("parameter_name", entry[3])
        else:
            node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureObject, -900, y)
        node.set_editor_property("texture", textures[tname])
        node.set_editor_property("sampler_type", sampler)
        if not mel.connect_material_expressions(node, "", custom, inp):
            raise RuntimeError("connect %s failed" % inp)
        y += 200

    if not mel.connect_material_property(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("connect final colour failed")

    mel.layout_material_expressions(mat)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat, False)
    log("material built: %s (%d expressions)" % (path, mel.get_num_material_expressions(mat)))
    return mat


def main():
    if os.environ.get("HARMONY_ONLY") == "dist":  # quick path: only the distance fields changed
        setup_distance("T_DistA")
        setup_distance("T_DistB")
        log("DONE (distance fields only)")
        return
    if os.environ.get("HARMONY_ONLY") == "inks":
        setup_texture("T_InkA", False, True)
        setup_texture("T_InkB", False, True)
        log("DONE (ink screens only)")
        return
    textures = {
        "T_Painting": setup_texture("T_Painting", True, True),
        "T_MaskA": setup_texture("T_MaskA", False, True),
        "T_MaskB": setup_texture("T_MaskB", False, True),
        "T_Field": setup_texture("T_Field", False, True),
        "T_DistA": setup_distance("T_DistA"),
        "T_DistB": setup_distance("T_DistB"),
        "T_Glow": setup_texture("T_Glow", True, False),
        "T_WallPhoto": setup_texture("T_WallPhoto", True, False),
        "T_InkA": setup_texture("T_InkA", False, True),
        "T_InkB": setup_texture("T_InkB", False, True),
    }
    setup_sound("Harmony_Show")
    for i in range(8):
        setup_sound("Pluck_%02d" % i)
    build_material(textures)
    log("DONE")


main()
