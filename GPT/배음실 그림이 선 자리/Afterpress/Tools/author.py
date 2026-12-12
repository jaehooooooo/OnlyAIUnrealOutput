"""Import the five generated source files from Intermediate/PressAssets or PRESS_ASSETS."""
import os
import json
from pathlib import Path
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
source = Path(os.environ.get("PRESS_ASSETS") or project / "Intermediate" / "PressAssets")
library = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
target = "/Game/Press"
library.make_directory(target)
imports = []
texture_names=["Pigment","Separation","Envelope","Contours","OriginalPaint","WaveScore"]
for name in [n+".png" for n in texture_names]+["Chamber.wav","Contact.wav"]+["Voice%d.wav"%i for i in range(7)]:
    task = u.AssetImportTask()
    task.filename = str(source / name)
    task.destination_path = target
    task.automated = True
    task.replace_existing = True
    task.save = True
    imports.append(task)
tools.import_asset_tasks(imports)
textures = {}
for name in texture_names:
    texture = library.load_asset(target + "/" + name)
    texture.set_editor_property("srgb", False)
    texture.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    texture.set_editor_property("mip_gen_settings", u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    texture.set_editor_property("address_x", u.TextureAddress.TA_CLAMP)
    texture.set_editor_property("address_y", u.TextureAddress.TA_CLAMP)
    texture.set_editor_property("never_stream", True)
    if name=="WaveScore": texture.set_editor_property("filter",u.TextureFilter.TF_NEAREST)
    library.save_loaded_asset(texture)
    textures[name] = texture
m = library.load_asset(target+"/M_Exposure") if library.does_asset_exist(target+"/M_Exposure") else tools.create_asset("M_Exposure", target, u.Material, u.MaterialFactoryNew())
m.set_editor_property("material_domain", u.MaterialDomain.MD_UI)
e = u.MaterialEditingLibrary
e.delete_all_material_expressions(m)
custom = e.create_material_expression(m, u.MaterialExpressionCustom, 0, 0)
custom.set_editor_property("description","Afterpress · exposure and registration")
bounds=json.loads((source/"ContourBounds.json").read_text())
definitions=",".join("float3(%.7f,%.7f,%.7f)"%tuple(b) for b in bounds)
custom.set_editor_property("code",(project/"Tools"/"Exposure.hlsl").read_text(encoding="utf-8-sig").replace("/*CONTOUR_BOUNDS*/",definitions))
custom.set_editor_property("output_type",u.CustomMaterialOutputType.CMOT_FLOAT3)
nodes = {}
def node(kind, name):
    obj = e.create_material_expression(m, kind, -520, len(nodes)*125)
    if name != "UV":
        obj.set_editor_property("parameter_name", name)
    nodes[name] = (obj,"")
    return obj
node(u.MaterialExpressionTextureCoordinate, "UV")
for name,value in [("Clock",-1.),("Lamp",.88),("Guide",0.)]:
    node(u.MaterialExpressionScalarParameter,name).set_editor_property("default_value",value)
for name,value in [("H0",(1,0,0,0)),("H1",(0,1,0,0)),("H2",(0,0,1,0)),("Gesture",(-10,0,0,0)),("Origin",(.16,.61,0,0))]:
    node(u.MaterialExpressionVectorParameter,name).set_editor_property("default_value",u.LinearColor(*value))
nodes["Hold"]=(nodes["Gesture"][0],"A")
for name in ["Bridge","WallL","WallM","WallR","RefL","RefM","RefR"]+["Hand%d"%i for i in range(7)]:
    vector=node(u.MaterialExpressionVectorParameter,name)
    vector.set_editor_property("default_value",u.LinearColor(0,0,1,1))
    if name!="Bridge":
        packed=e.create_material_expression(m,u.MaterialExpressionAppendVector,-270,len(nodes)*125)
        if not e.connect_material_expressions(vector,"",packed,"A") or not e.connect_material_expressions(vector,"A",packed,"B"):
            raise RuntimeError("Cannot pack room anchors: "+name)
        nodes[name]=(packed,"")
for name in ["MarkA","MarkB","MarkC","TouchA","TouchB","TouchC","TouchD","ExhibitX","ExhibitY","ExhibitW"]:
    node(u.MaterialExpressionVectorParameter,name).set_editor_property("default_value",u.LinearColor(-100,0,0,0))
for param,name in [("Pigment","Pigment"),("Masks","Separation"),("Envelope","Envelope"),("StageView","Pigment"),("ReliefView","Pigment"),("ExhibitView","Pigment"),("Shapes","Contours"),("Paint","OriginalPaint"),("Cue","WaveScore")]:
    tex = node(u.MaterialExpressionTextureObjectParameter,param)
    tex.set_editor_property("texture",textures[name])
    tex.set_editor_property("sampler_type",u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
inputs=[]
for name in nodes:
    i=u.CustomInput()
    i.set_editor_property("input_name",name)
    inputs.append(i)
custom.set_editor_property("inputs",inputs)
for name,(obj,out) in nodes.items():
    if not e.connect_material_expressions(obj,out,custom,name):
        raise RuntimeError("Unconnected shader input "+name)
if not e.connect_material_property(custom,"",u.MaterialProperty.MP_EMISSIVE_COLOR):
    raise RuntimeError("No material output")
if os.environ.get("PRESS_DEFER_COMPILE") != "1":
    e.recompile_material(m)
library.save_loaded_asset(m)

hall_path=target+"/M_Hall"
hall=library.load_asset(hall_path) if library.does_asset_exist(hall_path) else tools.create_asset("M_Hall",target,u.Material,u.MaterialFactoryNew())
hall.set_editor_property("two_sided",True)
hall.set_editor_property("used_with_instanced_static_meshes",True)
e.delete_all_material_expressions(hall)
finish=e.create_material_expression(hall,u.MaterialExpressionCustom,0,-60)
finish.set_editor_property("code",(project/"Tools"/"HallFinish.hlsl").read_text(encoding="utf-8-sig"))
finish.set_editor_property("output_type",u.CustomMaterialOutputType.CMOT_FLOAT3)
expressions={}
def hall_node(name,kind,value=None):
    item=e.create_material_expression(hall,kind,-520,120*len(expressions))
    if value is not None:
        item.set_editor_property("parameter_name",name)
        item.set_editor_property("default_value",value)
    expressions[name]=item
    return item
tint=hall_node("Tint",u.MaterialExpressionVectorParameter,u.LinearColor(.47,.28,.12,1))
metal=hall_node("Metal",u.MaterialExpressionScalarParameter,.7)
rough=hall_node("Rough",u.MaterialExpressionScalarParameter,.28)
for name,default in [("Glow",.025),("Beat",0.),("Front",-5000.)]:
    hall_node(name,u.MaterialExpressionScalarParameter,default)
hall_node("N",u.MaterialExpressionPixelNormalWS)
hall_node("V",u.MaterialExpressionCameraVectorWS)
hall_node("P",u.MaterialExpressionWorldPosition)
inputs=[]
for name in expressions:
    if name=="Rough": continue
    ci=u.CustomInput()
    ci.set_editor_property("input_name",name)
    inputs.append(ci)
finish.set_editor_property("inputs",inputs)
for name,item in expressions.items():
    if name!="Rough" and not e.connect_material_expressions(item,"",finish,name): raise RuntimeError("Hall input "+name)
surface=e.create_material_expression(hall,u.MaterialExpressionCustom,0,320)
surface.set_editor_property("code",(project/"Tools"/"HallSurface.hlsl").read_text(encoding="utf-8-sig"))
surface.set_editor_property("output_type",u.CustomMaterialOutputType.CMOT_FLOAT3)
def connect_inputs(material_node,pins):
    sockets=[]
    for name in pins:
        ci=u.CustomInput()
        ci.set_editor_property("input_name",name)
        sockets.append(ci)
    material_node.set_editor_property("inputs",sockets)
    for name,item in pins.items():
        if not e.connect_material_expressions(item,"",material_node,name): raise RuntimeError("Material input "+name)
connect_inputs(surface,{name:expressions[name] for name in ["P","Tint","Metal"]})
for item,prop in [(surface,u.MaterialProperty.MP_BASE_COLOR),(metal,u.MaterialProperty.MP_METALLIC),(rough,u.MaterialProperty.MP_ROUGHNESS),(finish,u.MaterialProperty.MP_EMISSIVE_COLOR)]:
    if not e.connect_material_property(item,"",prop): raise RuntimeError("Hall surface property")
e.layout_material_expressions(hall)
if os.environ.get("PRESS_DEFER_COMPILE")!="1": e.recompile_material(hall)
library.save_loaded_asset(hall)
shaft_path=target+"/M_Shaft"
shaft=library.load_asset(shaft_path) if library.does_asset_exist(shaft_path) else tools.create_asset("M_Shaft",target,u.Material,u.MaterialFactoryNew())
shaft.set_editor_property("blend_mode",u.BlendMode.BLEND_ADDITIVE)
shaft.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
shaft.set_editor_property("two_sided",True)
e.delete_all_material_expressions(shaft)
def shaft_expression(kind,x,y):
    return e.create_material_expression(shaft,kind,x,y)
col=shaft_expression(u.MaterialExpressionVectorParameter,-520,-340)
col.set_editor_property("parameter_name","Tint")
col.set_editor_property("default_value",u.LinearColor(.25,.65,1.,1.))
source_pin=shaft_expression(u.MaterialExpressionVectorParameter,-520,-185)
source_pin.set_editor_property("parameter_name","Source")
dist=shaft_expression(u.MaterialExpressionScalarParameter,-520,-50)
dist.set_editor_property("parameter_name","LengthCm")
dist.set_editor_property("default_value",850.)
opacity=shaft_expression(u.MaterialExpressionCustom,-60,200)
opacity.set_editor_property("output_type",u.CustomMaterialOutputType.CMOT_FLOAT1)
opacity.set_editor_property("code","float u=saturate(length(P-Source)/max(1.,LengthCm)); float fringe=smoothstep(.015,.62,abs(dot(normalize(N),normalize(V)))); return .009*fringe*smoothstep(.04,.24,u)*(1.-smoothstep(.49,1.,u))*(1.-.67*u);")
connect_inputs(opacity,{"P":shaft_expression(u.MaterialExpressionWorldPosition,-520,80),"N":shaft_expression(u.MaterialExpressionPixelNormalWS,-520,200),"V":shaft_expression(u.MaterialExpressionCameraVectorWS,-520,320),"Source":source_pin,"LengthCm":dist})
e.connect_material_property(col,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
e.connect_material_property(opacity,"",u.MaterialProperty.MP_OPACITY)
e.layout_material_expressions(shaft)
if os.environ.get("PRESS_DEFER_COMPILE")!="1": e.recompile_material(shaft)
library.save_loaded_asset(shaft)
for task in imports:
    if not task.imported_object_paths: raise RuntimeError(task.filename)
u.log("AFTERPRESS ASSETS READY")
