# Builds the models with blend shapes of the importer tests with Blender (5.3 made those of the repository):
#   blender -b --factory-startup --python make_test_files.py -- tests/data/shapes
import os
import sys

import bpy

out = sys.argv[sys.argv.index("--") + 1]
os.makedirs(out, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.fps = 24
scene.frame_start = 1
scene.frame_end = 25

# A plate of 2 m standing up, of 3 by 3 vertices, whose middle and corners move.
vertices = [(x, 0.0, z) for z in (-1.0, 0.0, 1.0) for x in (-1.0, 0.0, 1.0)]
faces = [(row * 3 + column, row * 3 + column + 1, row * 3 + column + 4, row * 3 + column + 3) for row in range(2) for column in range(2)]
mesh = bpy.data.meshes.new("Face")
mesh.from_pydata(vertices, [], faces)
mesh.update()
layer = mesh.uv_layers.new()
for loop in mesh.loops:
    x, _, z = vertices[loop.vertex_index]
    layer.data[loop.index].uv = ((x + 1.0) / 2.0, (z + 1.0) / 2.0)
for polygon in mesh.polygons:
    polygon.use_smooth = True
face = bpy.data.objects.new("Face", mesh)
scene.collection.objects.link(face)

face.shape_key_add(name="Basis")
# The middle comes forward by half a meter, which turns the normals around it.
nose = face.shape_key_add(name="nose")
nose.data[4].co = (0.0, -0.5, 0.0)
# A quarter of it shows as the file has it.
nose.value = 0.25
# The two upper corners rise by a quarter of a meter.
smile = face.shape_key_add(name="smile")
smile.data[6].co = (-1.0, 0.0, 1.25)
smile.data[8].co = (1.0, 0.0, 1.25)
smile.value = 0.0

# "Grin": the smile comes in half a second, and goes in as much; the nose stays still.
smile.keyframe_insert("value", frame=1)
smile.value = 1.0
smile.keyframe_insert("value", frame=13)
smile.value = 0.0
smile.keyframe_insert("value", frame=25)
action = mesh.shape_keys.animation_data.action
action.name = "Grin"
try:
    curves = list(action.fcurves)
except AttributeError:
    curves = [curve for layer_ in action.layers for strip in layer_.strips for bag in strip.channelbags for curve in bag.fcurves]
for curve in curves:
    for key in curve.keyframe_points:
        key.interpolation = "LINEAR"
scene.frame_set(1)

bpy.ops.export_scene.gltf(filepath=os.path.join(out, "face.glb"), export_format="GLB", export_morph=True, export_morph_normal=True, export_animations=True,
                          export_force_sampling=True, export_optimize_animation_size=False)
bpy.ops.export_scene.fbx(filepath=os.path.join(out, "face.fbx"), object_types={"MESH"}, bake_anim=True, bake_anim_use_all_actions=False,
                         bake_anim_use_nla_strips=False, axis_forward="-Z", axis_up="Y", use_mesh_modifiers=False)
