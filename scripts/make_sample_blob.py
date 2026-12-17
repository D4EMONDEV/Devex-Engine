# Builds the blob of the sandbox, a small character whose face is made of blend shapes, with Blender (5.3 made the one of the
# repository):
#   blender -b --factory-startup --python scripts/make_sample_blob.py -- samples/sandbox/assets/models/blob.glb
import math
import sys

import bpy

out = sys.argv[sys.argv.index("--") + 1]

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.fps = 24


def material(name, color, roughness):
    made = bpy.data.materials.new(name)
    if made.node_tree is None:
        made.use_nodes = True
    shader = next((node for node in made.node_tree.nodes if node.type == "BSDF_PRINCIPLED"), None)
    if shader is None:
        shader = made.node_tree.nodes.new("ShaderNodeBsdfPrincipled")
    shader.inputs["Base Color"].default_value = (*color, 1.0)
    shader.inputs["Roughness"].default_value = roughness
    shader.inputs["Metallic"].default_value = 0.0
    return made


materials = [material("Skin", (0.18, 0.62, 0.32), 0.35), material("White", (0.95, 0.95, 0.95), 0.25),
             material("Black", (0.015, 0.015, 0.02), 0.2), material("Mouth", (0.32, 0.03, 0.05), 0.5)]

vertices, faces, slots, parts = [], [], [], []


def ball(center, radius, rings, segments, slot, part):
    """A sphere around a center, with a radius along each axis, its poles up and down."""
    first = len(vertices)
    for ring in range(rings + 1):
        polar = math.pi * ring / rings
        for segment in range(segments):
            around = 2.0 * math.pi * segment / segments
            vertices.append((center[0] + radius[0] * math.sin(polar) * math.cos(around), center[1] + radius[1] * math.sin(polar) * math.sin(around),
                             center[2] + radius[2] * math.cos(polar)))
            parts.append(part)
    for ring in range(rings):
        for segment in range(segments):
            a = first + ring * segments + segment
            b = first + ring * segments + (segment + 1) % segments
            face = [a, a + segments, b + segments, b]
            if ring == 0:
                face = [a, a + segments, b + segments]
            elif ring == rings - 1:
                face = [a, a + segments, b]
            faces.append(face)
            slots.append(slot)


# Looking along -Y, one meter tall, its feet at the origin.
ball((0.0, 0.0, 0.5), (0.52, 0.48, 0.5), 24, 40, 0, "body")
for side in (-1.0, 1.0):
    ball((side * 0.17, -0.40, 0.66), (0.095, 0.06, 0.12), 14, 20, 1, "eye")
    ball((side * 0.165, -0.452, 0.655), (0.045, 0.02, 0.06), 10, 16, 2, "pupil")
ball((0.0, 0.0, 0.43), (0.14, 0.02, 0.018), 12, 28, 3, "mouth")


def width(z):
    """The body is wider below."""
    return 1.0 + 0.22 * (1.0 - z) ** 2


def skin(x, z):
    """Where the front of the body is."""
    inside = 1.0 - (x / (0.52 * width(z))) ** 2 - ((z - 0.5) / 0.5) ** 2
    return -0.48 * width(z) * math.sqrt(max(inside, 0.0))


# And flat where it stands. The mouth lies on it.
def shaped(index, point):
    x, y, z = point
    if parts[index] == "mouth":
        return (x, y + skin(x, z), z)
    if parts[index] != "body":
        return point
    return (x * width(z), y * width(z), max(z, 0.02))


vertices[:] = [shaped(index, point) for index, point in enumerate(vertices)]

mesh = bpy.data.meshes.new("Blob")
mesh.from_pydata(vertices, [], faces)
for one in materials:
    mesh.materials.append(one)
for polygon, slot in zip(mesh.polygons, slots):
    polygon.material_index = slot
    polygon.use_smooth = True
mesh.update()
blob = bpy.data.objects.new("Blob", mesh)
scene.collection.objects.link(blob)
blob.shape_key_add(name="Basis")


def shape(name, move):
    key = blob.shape_key_add(name=name)
    key.value = 0.0
    for index, point in enumerate(vertices):
        key.data[index].co = move(parts[index], *point)
    return key


def on_skin(x, y, z, to_x, to_z):
    """Slides a point of the mouth along the body."""
    return (to_x, y - skin(x, z) + skin(to_x, to_z), to_z)


def smile(part, x, y, z):
    if part == "mouth":
        return on_skin(x, y, z, x * 1.35, z + 2.6 * x * x - 0.02)
    if part == "eye" or part == "pupil":
        # The cheeks push the eyes up a little.
        return (x, y, 0.66 + (z - 0.66) * 0.86 + 0.012)
    return (x, y, z)


def opened(part, x, y, z):
    if part == "mouth":
        return on_skin(x, y, z, x * 0.62, 0.41 + (z - 0.43) * 5.2)
    return (x, y, z)


def blink(part, x, y, z):
    if part == "eye" or part == "pupil":
        return (x, y + (0.035 if part == "pupil" else 0.0), 0.65 + (z - 0.66) * 0.1)
    return (x, y, z)


def surprise(part, x, y, z):
    center = 0.17 if x > 0.0 else -0.17
    if part == "eye":
        return (center + (x - center) * 1.25, y - 0.01, 0.68 + (z - 0.66) * 1.3)
    if part == "pupil":
        return (center + (x - center) * 0.75, y - 0.02, 0.69 + (z - 0.66) * 0.75)
    return (x, y, z)


def squash(part, x, y, z):
    return (x * 1.18, y * 1.18, z * 0.72)


def stretch(part, x, y, z):
    return (x * 0.86, y * 0.86, z * 1.28)


keys = {name: shape(name, move) for name, move in
        (("smile", smile), ("open", opened), ("blink", blink), ("surprise", surprise), ("squash", squash), ("stretch", stretch))}


def take(name, moves, height):
    """An animation of the shapes, and of the object by its height, kept for the export as a track of its own."""
    keyed = mesh.shape_keys
    keyed.animation_data_create()
    keyed.animation_data.action = bpy.data.actions.new(name + " face")
    for shape_name, points in moves.items():
        for frame, value in points:
            keys[shape_name].value = value
            keys[shape_name].keyframe_insert("value", frame=frame)
        keys[shape_name].value = 0.0
    blob.animation_data_create()
    blob.animation_data.action = bpy.data.actions.new(name)
    for frame, up in height:
        blob.location = (0.0, 0.0, up)
        blob.keyframe_insert("location", index=2, frame=frame)
    blob.location = (0.0, 0.0, 0.0)
    for owner in (keyed, blob):
        track = owner.animation_data.nla_tracks.new()
        track.name = name
        strip = track.strips.new(name, 1, owner.animation_data.action)
        strip.name = name
        owner.animation_data.action = None


# It hops, squashed as it lands and stretched as it leaves, and blinks in the air.
take("Hop", {"squash": [(1, 0.0), (5, 1.0), (9, 0.0), (21, 0.0), (25, 0.9), (31, 0.0)], "stretch": [(5, 0.0), (9, 1.0), (15, 0.0), (19, 0.6), (22, 0.0)],
             "smile": [(1, 0.6), (15, 1.0), (31, 0.6)], "blink": [(12, 0.0), (14, 1.0), (16, 0.0)]},
     [(1, 0.0), (7, 0.0), (15, 0.75), (22, 0.0), (31, 0.0)])
# It says something, its mouth at the pace of syllables.
take("Talk", {"open": [(1, 0.0), (4, 0.9), (7, 0.2), (10, 0.7), (13, 0.1), (17, 1.0), (21, 0.3), (24, 0.8), (29, 0.0), (41, 0.0)],
              "smile": [(1, 0.2), (21, 0.0), (41, 0.2)], "blink": [(33, 0.0), (35, 1.0), (37, 0.0)], "squash": [(1, 0.0), (17, 0.15), (41, 0.0)]},
     [(1, 0.0), (41, 0.0)])

bpy.ops.object.select_all(action="DESELECT")
scene.frame_start = 1
scene.frame_end = 41
bpy.ops.export_scene.gltf(filepath=out, export_format="GLB", export_animation_mode="NLA_TRACKS", export_morph=True, export_morph_normal=True,
                          export_morph_animation=True, export_animations=True, export_force_sampling=True, export_yup=True)
