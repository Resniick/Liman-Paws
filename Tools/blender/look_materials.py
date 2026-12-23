"""Materials for the pictures taken inside Blender. The game has its own."""
import os

import bpy
import numpy as np


def _shader(material, **values):
    material.use_nodes = True
    shader = material.node_tree.nodes["Principled BSDF"]
    for key, value in values.items():
        shader.inputs[key.replace("_", " ")].default_value = value
    return shader


def _picture(material, path, target, plain=False):
    node = material.node_tree.nodes.new("ShaderNodeTexImage")
    node.image = bpy.data.images.load(path)
    node.image.alpha_mode = "CHANNEL_PACKED"  # The fourth channel is a mask, not transparency.
    if plain:
        node.image.colorspace_settings.name = "Non-Color"
    material.node_tree.links.new(node.outputs["Color"], target)
    return node


def dress(cat, balls, whiskers, hairs, colors, folder, name="T_CatCoat"):
    coat = cat.data.materials[0]
    _picture(coat, os.path.join(folder, f"{name}.png"), _shader(coat, Roughness=0.7).inputs["Base Color"])
    _shader(whiskers.data.materials[0], Base_Color=(0.9, 0.9, 0.88, 1), Roughness=0.4)

    # An iris with a slit pupil, drawn from the flat coordinates.
    eye = balls[0].data.materials[0]
    size = 256
    v, u = (np.mgrid[0:size, 0:size] + 0.5) / size * 2 - 1
    r, angle = np.hypot(u, v), np.arctan2(v, u)
    fibres = 0.8 + 0.2 * np.sin(angle * 40 + np.sin(angle * 7) * 3)
    iris = np.stack((0.45 * fibres, 0.50 * fibres, 0.09 * fibres), -1) * (1 - 0.5 * r)[..., None]
    pupil = np.clip(((np.abs(u) / 0.09) ** 2 + (v / 0.30) ** 2 - 1) * 4, 0, 1)
    edge = np.clip((0.41 - r) * 22, 0, 1)
    pixels = np.concatenate((iris * (pupil * edge)[..., None] + 0.01, np.ones((size, size, 1))), -1).astype(np.float32)
    image = bpy.data.images.new("Iris", size, size, float_buffer=True)
    image.pixels.foreach_set(pixels.ravel())
    node = eye.node_tree.nodes.new("ShaderNodeTexImage") if eye.use_nodes else None
    shader = _shader(eye, Roughness=0.05)
    node = eye.node_tree.nodes.new("ShaderNodeTexImage")
    node.image = image
    eye.node_tree.links.new(node.outputs["Color"], shader.inputs["Base Color"])

    data = bpy.data.hair_curves.new("Fur")
    data.add_curves([hairs.shape[1]] * len(hairs))
    data.position_data.foreach_set("vector", hairs.ravel())
    thickness = data.attributes.new("radius", "FLOAT", "POINT")
    thickness.data.foreach_set("value", np.tile(np.linspace(0.009, 0.002, hairs.shape[1]), len(hairs)).astype(np.float32))
    tint = data.attributes.new("tint", "FLOAT_COLOR", "CURVE")
    tint.data.foreach_set("color", np.concatenate((colors, np.ones((len(colors), 1), np.float32)), 1).ravel())
    fur = bpy.data.materials.new("Fur")
    shader = _shader(fur, Roughness=0.55)
    node = fur.node_tree.nodes.new("ShaderNodeAttribute")
    node.attribute_name = "tint"
    fur.node_tree.links.new(node.outputs["Color"], shader.inputs["Base Color"])
    data.materials.append(fur)
    bpy.context.collection.objects.link(bpy.data.objects.new("Fur", data))
