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


def dress(cat, balls, whiskers, hairs, colors, thick, folder, name="T_CatCoat"):
    coat = cat.data.materials[0]
    _picture(coat, os.path.join(folder, f"{name}.png"), _shader(coat, Roughness=0.7).inputs["Base Color"])
    _shader(whiskers.data.materials[0], Base_Color=(0.9, 0.9, 0.88, 1), Roughness=0.4)

    # An iris with a slit pupil, drawn from the flat coordinates. The same numbers as M_CatEye in import_cat.py.
    eye = balls[0].data.materials[0]
    size = 1024
    v, u = (np.mgrid[0:size, 0:size] + 0.5) / size * 2 - 1
    r, angle = np.hypot(u, v), np.arctan2(v, u)
    smooth = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
    fibres = 0.86 + 0.14 * np.sin(angle * 61 + np.sin(angle * 9) * 3 + r * 20) * np.clip(r * 7, 0, 1)
    middle, rim = np.array((0.30, 0.33, 0.16)), np.array((0.135, 0.19, 0.095))
    t = smooth(0.05, 0.26, r)[..., None]
    iris = (middle * (1 - t) + rim * t) * fibres[..., None]
    pupil = smooth(0.8, 1.15, np.hypot(u / 0.017, v / 0.09))
    edge = 1 - 0.85 * smooth(0.255, 0.30, r)
    shade = 0.45 + 0.55 * smooth(0.16, 0.02, v)
    pixels = np.concatenate((iris * (pupil * edge * shade)[..., None] + 0.003, np.ones((size, size, 1))), -1).astype(np.float32)
    image = bpy.data.images.new("Iris", size, size, float_buffer=True, is_data=True)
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
    thickness.data.foreach_set("value", (np.linspace(0.009, 0.002, hairs.shape[1])[None] * thick[:, None]).ravel().astype(np.float32))
    # Each hair is dark at the root and at the tip, with a light band between, as M_CatFur draws it.
    seed, along = np.random.default_rng(1).random(len(hairs))[:, None], np.linspace(0, 1, hairs.shape[1])[None]
    band = 0.80 + 0.32 * smooth(0.15, 0.45, along) - 0.62 * smooth(0.62, 0.95, along) * smooth(0.35, 0.75, seed)
    shown = np.clip(colors[:, None] * band[..., None] * (0.86 + 0.28 * seed[..., None]), 0, 1)
    tint = data.attributes.new("tint", "FLOAT_COLOR", "POINT")
    tint.data.foreach_set("color", np.concatenate((shown, np.ones(shown.shape[:2] + (1,))), -1).astype(np.float32).ravel())
    fur = bpy.data.materials.new("Fur")
    shader = _shader(fur, Roughness=0.55)
    node = fur.node_tree.nodes.new("ShaderNodeAttribute")
    node.attribute_name = "tint"
    fur.node_tree.links.new(node.outputs["Color"], shader.inputs["Base Color"])
    data.materials.append(fur)
    bpy.context.collection.objects.link(bpy.data.objects.new("Fur", data))
