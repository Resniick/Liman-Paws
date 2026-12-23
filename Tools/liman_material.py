"""Building materials from scripts."""
import unreal

import liman_assets

LIB = unreal.MaterialEditingLibrary
OUT = unreal.MaterialProperty


def new_material(path):
    liman_assets.clear_for(path)
    folder, name = path.rsplit("/", 1)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, unreal.Material, unreal.MaterialFactoryNew())


def node(material, kind, x, y, **settings):
    made = LIB.create_material_expression(material, kind, x, y)
    for key, value in settings.items():
        made.set_editor_property(key, value)
    return made


def link(source, pin, target, target_pin):
    if not LIB.connect_material_expressions(source, pin, target, target_pin):
        names = [str(n) for n in LIB.get_material_expression_input_names(target)]
        raise RuntimeError(f"{target.get_name()} has no input '{target_pin}' for {source.get_name()}, only {names}")


def output(source, pin, which):
    if not LIB.connect_material_property(source, pin, which):
        raise RuntimeError(f"Could not connect {source.get_name()}.{pin} to {which}")


def finish(material, path):
    LIB.recompile_material(material)
    liman_assets.save(material, path)


def shader(m, x, y, code, result, inputs):
    """A few lines of shader code. inputs is {name: node} or {name: (node, pin)}."""
    made = node(m, unreal.MaterialExpressionCustom, x, y, code=code, output_type=result)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    made.set_editor_property("inputs", pins)
    for name, source in inputs.items():
        link(*(source if isinstance(source, tuple) else (source, "")), made, name)
    return made


def number(m, value, x=-300, y=0):
    return node(m, unreal.MaterialExpressionConstant, x, y, r=value)


def picture(m, name, texture, x, y, plain=False, raw=False, **settings):
    """A texture that a material instance can swap for another. plain is a normal map, raw is plain numbers."""
    types = unreal.MaterialSamplerType
    kind = types.SAMPLERTYPE_NORMAL if plain else types.SAMPLERTYPE_LINEAR_COLOR if raw else types.SAMPLERTYPE_COLOR
    return node(m, unreal.MaterialExpressionTextureSampleParameter2D, x, y, parameter_name=name, texture=texture,
                sampler_type=kind, **settings)
