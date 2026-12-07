"""Add two care loops to the existing human rig without rebuilding its meshes."""
import math
import json
from pathlib import Path
import bpy
from mathutils import Vector, Quaternion

ROOT = Path(__file__).resolve().parent
CLIPS = [('sit', 61, True), ('bandage', 61, True)]


def create_care_clips(rig):
    records = []
    rig.animation_data_create()

    def aim(name, direction):
        bone = rig.pose.bones[name]
        rest = bone.bone.matrix_local.to_quaternion()
        desired = Vector((0, 1, 0)).rotation_difference(Vector(direction).normalized())
        parent = bone.parent
        parent_rotation = parent.matrix.to_quaternion() if parent else Quaternion()
        parent_rest = parent.bone.matrix_local.to_quaternion() if parent else Quaternion()
        local_rest = parent_rest.inverted() @ rest
        bone.rotation_euler = (local_rest.inverted() @ parent_rotation.inverted() @ desired).to_euler('XYZ')
        bpy.context.view_layer.update()

    def reach(side, target):
        upper = rig.pose.bones['upper_arm.' + side]
        lower = rig.pose.bones['forearm.' + side]
        shoulder = upper.head.copy()
        delta = Vector(target) - shoulder
        a, b = upper.length, lower.length
        distance = min(delta.length, a + b - .002)
        direction = delta.normalized()
        pole = Vector((1 if side == 'L' else -1, .2, -.4))
        pole = (pole - direction * pole.dot(direction)).normalized()
        along = (a*a - b*b + distance*distance) / (2*distance)
        elbow = shoulder + direction*along + pole*math.sqrt(max(0, a*a-along*along))
        aim(upper.name, elbow - shoulder)
        aim(lower.name, shoulder + direction*distance - lower.head)
        aim('hand.' + side, direction)

    for name, length, loop in CLIPS:
        action_name = 'humanoid__' + name
        old = bpy.data.actions.get(action_name)
        for track in list(rig.animation_data.nla_tracks):
            if track.name == name:
                rig.animation_data.nla_tracks.remove(track)
        if old:
            bpy.data.actions.remove(old)
        action = bpy.data.actions.new(action_name)
        action.use_fake_user = True
        action['loop'] = True
        action['root_motion'] = 'in_place; sit root lowered 0.49m for a 0.43m seat'
        rig.animation_data.action = action
        for frame in range(1, length + 1, 2):
            phase = (frame - 1) / (length - 1) * math.tau
            for bone in rig.pose.bones:
                bone.rotation_mode = 'XYZ'
                bone.rotation_euler = (0, 0, 0)
                bone.location = (0, 0, 0)
            if name == 'sit':
                rig.pose.bones['root'].location.y = -.49
                bpy.context.view_layer.update()
                for side in ('L', 'R'):
                    aim('thigh.' + side, (0, -1, 0))
                    aim('shin.' + side, (0, 0, -1))
                    aim('foot.' + side, (0, -.18, -.04))
                rig.pose.bones['spine'].rotation_euler.x = .025*math.sin(phase)
                bpy.context.view_layer.update()
                for side, sign in [('L', 1), ('R', -1)]:
                    reach(side, (sign*.19, -.30, .69))
            else:
                rig.pose.bones['spine'].rotation_euler.x = .16 + .015*math.sin(phase)
                bpy.context.view_layer.update()
                # Two hands circle the seated partner's forearm in the XZ plane.
                for side, offset in [('L', 0), ('R', math.pi)]:
                    angle = phase + offset
                    reach(side, (.14*math.cos(angle), -.48, 1.02 + .12*math.sin(angle)))
            for bone in rig.pose.bones:
                bone.keyframe_insert('rotation_euler', frame=frame, group=bone.name)
                bone.keyframe_insert('location', frame=frame, group=bone.name)
        rig.animation_data.action = None
        track = rig.animation_data.nla_tracks.new()
        track.name = name
        track.strips.new(name, 1, action)
        track.mute = True
        records.append(dict(name=name, frames=[1, length], seconds=2.0, loop=loop, events={}))
    for bone in rig.pose.bones:
        bone.rotation_euler = (0, 0, 0)
        bone.location = (0, 0, 0)
    bpy.context.scene.frame_set(1)
    return records


if __name__ == '__main__':
    bpy.ops.wm.open_mainfile(filepath=str(ROOT / 'humanoid.blend'))
    bpy.context.preferences.filepaths.save_version = 0
    rig = next(obj for obj in bpy.context.scene.objects if obj.type == 'ARMATURE')
    records = create_care_clips(rig)
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT / 'humanoid.blend'))
    for track in rig.animation_data.nla_tracks:
        track.mute = False
    bpy.ops.export_scene.gltf(filepath=str(ROOT / 'humanoid.glb'), export_format='GLB',
        use_visible=True, export_animations=True, export_animation_mode='NLA_TRACKS',
        export_force_sampling=True, export_yup=True, export_extras=True)
    path = ROOT / 'manifest.json'
    manifest = json.loads(path.read_text(encoding='utf-8'))
    clips = manifest['packs']['humanoid']['clips']
    clips[:] = [clip for clip in clips if clip['name'] not in ('sit', 'bandage')] + records
    path.write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding='utf-8')
    print('CARE_CLIPS_COMPLETE', flush=True)
