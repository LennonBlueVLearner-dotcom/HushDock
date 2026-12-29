"""Build demonstration materials in this project only. The gameplay plugins need no assets."""
from pathlib import Path
import unreal as u

root = "/Game/HushDock"
edit = u.MaterialEditingLibrary
assets = u.get_editor_subsystem(u.EditorAssetSubsystem)
owner = "HushDockGenerated"
factory = u.AssetToolsHelpers.get_asset_tools()
def node(mat, kind, x, y, **props):
    expr = edit.create_material_expression(mat, kind, x, y)
    for key, value in props.items():
        expr.set_editor_property(key, value)
    return expr

def material(name, translucent=False, shader=None):
    path = root + "/" + name
    if assets.does_asset_exist(path):
        mat = assets.load_asset(path)
        if assets.get_metadata_tag(mat, owner) != "1":
            raise RuntimeError("Refusing to replace user material " + path)
        if name in ("M_HD_Glass", "M_HD_Signal"):
            return
        edit.delete_all_material_expressions(mat)
    else:
        mat = factory.create_asset(name, root, u.Material, u.MaterialFactoryNew())
    assets.set_metadata_tag(mat, owner, "1")
    mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    if translucent:
        mat.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)
    color = node(mat, u.MaterialExpressionVertexColor, -1000, 0)
    out = color
    if shader:
        inputs = [
            ("Albedo", color, ""),
            ("Surface", node(mat, u.MaterialExpressionTextureCoordinate, -1000, 180), ""),
            ("P", node(mat, u.MaterialExpressionWorldPosition, -1000, 360), ""),
            ("N", node(mat, u.MaterialExpressionPixelNormalWS, -1000, 540), ""),
            ("Eye", node(mat, u.MaterialExpressionCameraVectorWS, -1000, 720), "")]
        for i, key in enumerate(["Lamps", "Runner", "Scout", "Shutter"]):
            param = node(mat, u.MaterialExpressionVectorParameter, -1000, 900+i*200, parameter_name=key)
            inputs.append((key, param, ""))
        slots = []
        for key, expr, output in inputs:
            s = u.CustomInput()
            s.set_editor_property("input_name",key)
            slots.append(s)
        out = node(mat, u.MaterialExpressionCustom, -420, 0,
                   inputs=slots, code=shader, description="HushDock / cutaway lighting",
                   output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
        for key, expr, output in inputs:
            if not edit.connect_material_expressions(expr, output, out, key):
                raise RuntimeError("Broken material input "+key)
    if not edit.connect_material_property(out, "", u.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("Broken color")
    if translucent and not edit.connect_material_property(color, "A", u.MaterialProperty.MP_OPACITY):
        raise RuntimeError("Broken opacity")
    edit.recompile_material(mat)
    if not assets.save_loaded_asset(mat):
        raise RuntimeError("Could not save " + name)

material("M_HD_Signal")
material("M_HD_Glass", translucent=True)
material("M_HD_Alloy", shader=Path(__file__).with_name("Alloy.hlsl").read_text(encoding="utf-8"))
u.log("HUSH_ASSETS_OK")
