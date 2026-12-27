"""Pictures of what a script made, so it can be judged without opening Blender."""
import math
import os

import bpy
from mathutils import Vector


def clear():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = 0.01  # One unit is one cm.


def light(sky=0.9, sun=3.2):
    scene = bpy.context.scene
    scene.world = bpy.data.worlds.new("Sky")
    scene.world.use_nodes = True
    background = scene.world.node_tree.nodes["Background"]
    background.inputs[0].default_value = (0.62, 0.72, 0.85, 1)
    background.inputs[1].default_value = sky
    lamp = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
    lamp.data.energy, lamp.data.angle = sun, 0.05
    lamp.data.color = (1.0, 0.93, 0.82)
    lamp.rotation_euler = (math.radians(50), 0, math.radians(110))
    scene.collection.objects.link(lamp)
    bpy.ops.mesh.primitive_plane_add(size=2000)
    ground = bpy.context.object
    material = bpy.data.materials.new("Ground")
    material.use_nodes = True
    material.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.42, 0.39, 0.35, 1)
    ground.data.materials.append(material)


def sheet(folder, name, target, views, distance, size=(640, 560), lens=60, samples=24):
    """One picture per view. A view is (name, degrees around, degrees up, optional target, optional distance)."""
    scene = bpy.context.scene
    camera = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
    camera.data.clip_start = max(0.1, distance / 200)
    camera.data.lens, camera.data.clip_end = lens, max(5000, distance * 3)
    scene.collection.objects.link(camera)
    scene.camera = camera
    scene.render.engine = "BLENDER_EEVEE"
    scene.eevee.taa_render_samples = samples
    scene.eevee.use_shadows = True
    scene.view_settings.view_transform = "AgX"
    scene.render.resolution_x, scene.render.resolution_y = size
    os.makedirs(folder, exist_ok=True)
    files = []
    for view in views:
        label, around, up = view[:3]
        at = Vector(view[3] if len(view) > 3 else target)
        away = view[4] if len(view) > 4 else distance
        a, u = math.radians(around), math.radians(up)
        camera.location = at + Vector((math.cos(a) * math.cos(u), math.sin(a) * math.cos(u), math.sin(u))) * away
        camera.rotation_euler = (at - camera.location).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = os.path.join(folder, f"{name}-{label}.png")
        bpy.ops.render.render(write_still=True)
        files.append(scene.render.filepath)
    return files


def montage(files, target, columns):
    """Puts pictures side by side in one file."""
    import numpy as np
    import OpenImageIO as oiio
    pictures = [oiio.ImageBuf(f).get_pixels(oiio.UINT8)[:, :, :3] for f in files]
    while len(pictures) % columns:
        pictures.append(np.zeros_like(pictures[0]))
    rows = [np.concatenate(pictures[i:i + columns], axis=1) for i in range(0, len(pictures), columns)]
    whole = np.ascontiguousarray(np.concatenate(rows, axis=0))
    out = oiio.ImageBuf(oiio.ImageSpec(whole.shape[1], whole.shape[0], 3, oiio.UINT8))
    out.set_pixels(oiio.ROI(), whole)
    out.write(target)
    for f in files:
        os.remove(f)
