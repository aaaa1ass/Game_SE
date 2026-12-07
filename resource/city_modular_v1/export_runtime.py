"""Bake authored Blender meshes into the game's 2.5D atlases. Does not run the game.

Run: blender --background --factory-startup --python export_runtime.py
Source .blend/.glb files are never saved or overwritten. NumPy rasterization avoids
headless graphics drivers and Blender thumbnail/render-cache side effects.
"""
import bpy
import numpy as np
import math
import struct
import json
import hashlib
import sys
from pathlib import Path
from mathutils import Matrix, Quaternion

ROOT = Path(__file__).resolve().parent
OUT = ROOT / 'runtime'
OUT.mkdir(exist_ok=True)
RECORDS = {}
SUPERSAMPLE = 2


def load(name):
    bpy.ops.wm.open_mainfile(filepath=str(ROOT / (name + '.blend')))
    return bpy.context.scene


def triangles(objects, matrix=None):
    deps = bpy.context.evaluated_depsgraph_get()
    result = []
    for obj in objects:
        if obj.type != 'MESH':
            continue
        evaluated = obj.evaluated_get(deps)
        mesh = evaluated.to_mesh()
        mesh.calc_loop_triangles()
        transform = evaluated.matrix_world if matrix is None else matrix @ evaluated.matrix_world
        vertices = np.array([tuple(transform @ v.co) for v in mesh.vertices], dtype=np.float32)
        for tri in mesh.loop_triangles:
            material = mesh.materials[tri.material_index] if mesh.materials else None
            color = tuple(material.diffuse_color[:3]) if material else (.4, .4, .4)
            result.append((vertices[list(tri.vertices)], color))
        evaluated.to_mesh_clear()
    return result


def raster(tris, width, height, foot, top=False):
    s = SUPERSAMPLE
    color = np.zeros((height*s, width*s, 4), dtype=np.float32)
    depth = np.full((height*s, width*s), -np.inf, dtype=np.float32)
    for xyz, rgb in tris:
        if top:
            px = xyz[:, 0] * 64
            py = (2 - xyz[:, 1]) * 64
            z = xyz[:, 2]
        else:
            px = (xyz[:, 0] - xyz[:, 1]) * 32 + foot[0]
            py = (xyz[:, 0] + xyz[:, 1]) * 16 - xyz[:, 2] * 39.191836 + foot[1]
            z = (xyz[:, 0] + xyz[:, 1]) * .612372 + xyz[:, 2] * .5
        px, py = px*s, py*s
        x0 = max(0, int(np.floor(px.min())))
        x1 = min(width*s-1, int(np.ceil(px.max())))
        y0 = max(0, int(np.floor(py.min())))
        y1 = min(height*s-1, int(np.ceil(py.max())))
        if x1 < x0 or y1 < y0:
            continue
        denominator = (py[1]-py[2])*(px[0]-px[2]) + (px[2]-px[1])*(py[0]-py[2])
        if abs(denominator) < 1e-7:
            continue
        xx, yy = np.meshgrid(np.arange(x0,x1+1)+.5, np.arange(y0,y1+1)+.5)
        a = ((py[1]-py[2])*(xx-px[2])+(px[2]-px[1])*(yy-py[2]))/denominator
        b = ((py[2]-py[0])*(xx-px[2])+(px[0]-px[2])*(yy-py[2]))/denominator
        c = 1-a-b
        zz = a*z[0]+b*z[1]+c*z[2]
        view = depth[y0:y1+1,x0:x1+1]
        mask = (a >= -1e-6) & (b >= -1e-6) & (c >= -1e-6) & (zz >= view)
        normal = np.cross(xyz[1]-xyz[0], xyz[2]-xyz[0])
        norm = np.linalg.norm(normal)
        light = .65 + .35*max(0, float(np.dot(normal/max(norm,1e-9), np.array((-.3,-.4,.866)))))
        linear = np.clip(np.array(rgb)*light, 0, 1)
        srgb = np.where(linear <= .0031308, linear*12.92, 1.055*linear**(1/2.4)-.055)
        rgba = np.array((*srgb, 1), dtype=np.float32)
        view[mask] = zz[mask]
        color[y0:y1+1,x0:x1+1][mask] = rgba
    # RGB is already premultiplied by coverage after averaging transparent samples.
    color = color.reshape(height,s,width,s,4).mean(axis=(1,3))
    return np.round(np.clip(color,0,1)*255).astype(np.uint8)


def save(name, pixels, foot, source, cells=None):
    h,w = pixels.shape[:2]
    payload = np.ascontiguousarray(pixels[::-1]).tobytes()
    checksum = 2166136261
    for value in payload:
        checksum = ((checksum ^ value)*16777619) & 0xffffffff
    (OUT/(name+'.rgba')).write_bytes(struct.pack('<8sIIII', b'GSESPR01',w,h,len(payload),checksum)+payload)
    RECORDS[name] = dict(width=w,height=h,foot=list(foot),source=source,cells=cells)
    print('ASSET',name,w,h,flush=True)


def active_meshes():
    return [o for o in bpy.context.scene.objects if o.type == 'MESH' and not o.hide_render]


def animate_pack(pack, styles):
    load(pack)
    rig = next(o for o in bpy.context.scene.objects if o.type == 'ARMATURE')
    for track in rig.animation_data.nla_tracks:
        track.mute = True
    defaults = active_meshes()
    clips = (['sit','bandage'] if '--care-only' in sys.argv else ['idle','walk','attack','sit','bandage']) if pack == 'humanoid' else ['idle','walk','fly'] if pack == 'flying' else ['idle','walk']
    for style in styles:
        objects = list(defaults)
        if style == 'brown':
            objects = [o for o in objects if o.name != 'jacket_torso']
            alternate = bpy.data.objects.get('torso_variant_brown')
            alternate.hide_set(False)
            alternate.hide_render = False
            objects.append(alternate)
            for obj in objects:
                if obj.name.startswith('sleeve'):
                    for slot in obj.material_slots:
                        slot.material = bpy.data.materials['cloth_brown']
        for clip in clips:
            action = bpy.data.actions[pack+'__'+clip]
            rig.animation_data.action = action
            if len(action.slots):
                rig.animation_data.action_slot = action.slots[0]
            length = {'idle':60,'walk':30,'attack':24,'fly':24,'sit':61,'bandage':61}[clip]
            atlas = np.zeros((4*128,8*96,4),dtype=np.uint8)
            # Original forward -Y maps to screen-down/left; rotate into 4 screen directions.
            for direction,angle in enumerate((3*math.pi/4,-3*math.pi/4,math.pi/4,-math.pi/4)):
                rotation = Matrix.Rotation(angle,4,'Z')
                for frame in range(8):
                    sample = 1+(length-1)*(frame/(7 if clip=='attack' else 8))
                    bpy.context.scene.frame_set(int(sample),subframe=sample-int(sample))
                    if pack == 'humanoid' and clip not in ('sit', 'bandage'):
                        # The authored bind pose is an A-pose. Lower shoulders in rig space
                        # before skin evaluation; preserve the sampled walk/attack rotations.
                        for side, sign in [('L', 1), ('R', -1)]:
                            bone = rig.pose.bones['upper_arm.' + side]
                            rest = rig.data.bones[bone.name].matrix_local.to_quaternion()
                            correction = (rest.inverted()
                                          @ Quaternion((0, 1, 0), sign * math.radians(35))
                                          @ rest)
                            bone.rotation_euler = (correction
                                                   @ bone.rotation_euler.to_quaternion()).to_euler('XYZ')
                    bpy.context.view_layer.update()
                    pixels = raster(triangles(objects, rotation),96,128,(48,108))
                    atlas[direction*128:(direction+1)*128,frame*96:(frame+1)*96] = pixels
            save(pack+'_'+style+'_'+clip,atlas,(48,108),pack+'.blend',dict(columns=8,rows=4,cell=[96,128]))


def modules(pack):
    load(pack)
    return {o.name.removeprefix('module__'):o for o in bpy.context.scene.objects if o.type=='EMPTY'}


def place(sources, name, location=(0,0,0), angle=0, scale=(1,1,1)):
    root = sources[name]
    transform = Matrix.Translation(location) @ Matrix.Rotation(angle,4,'Z') @ Matrix.Diagonal((*scale,1)) @ root.matrix_world.inverted()
    return triangles(list(root.children_recursive),transform)


def static_assets():
    sources = modules('environment')
    for name,parts in [
        ('tree',[('tree_trunk',(0,0,0)),('tree_crown',(0,0,2.7)),('tree_guard',(0,0,0))]),
        ('lamp',[('street_lamp',(0,0,0))]),
        ('bollard',[('bollard',(0,0,0))])]:
        tris = sum((place(sources,part,loc) for part,loc in parts),[])
        save(name,raster(tris,512,512,(256,300)),(256,300),'environment.blend')
    for name,module in [('road','road_2m'),('pavement','sidewalk_2m')]:
        save(name,raster(place(sources,module),128,128,(0,0),top=True),(0,0),'environment.blend')
    sources = modules('residential')
    for name,module in [('crate','cardboard_box'),('bottle','bottle'),('washer','washing_machine'),('table','table'),('cabinet','cabinet_base')]:
        save(name,raster(place(sources,module),512,512,(256,300)),(256,300),'residential.blend')
    # Street information/utility kiosk assembled from existing cabinet, door and glass modules.
    tris = place(sources,'cabinet_base',scale=(1,1,1.7))+place(sources,'cabinet_door',(0,-.30,.55))
    save('kiosk',raster(tris,512,512,(256,300)),(256,300),'residential.blend')
    for variant in range(2):
        tris=[]
        def add(part,loc,angle=0):
            tris.extend(place(sources,part,loc,angle,scale=(.75,.75,1)))
        for x in [0,1.5]:
            for y in [0,1.5]:add('floor_2m',(x,y,0))
        for x in [0,1.5]:
            add('wall_doorway_2m' if x==0 else 'wall_window_2m',(x,3,0))
            add('wall_doorway_2m' if x==0 else 'wall_window_2m',(x,0,0))
        for y in [0,1.5]:
            add('wall_window_2m',(0,y,0),math.pi/2)
            add('wall_window_2m',(3,y,0),math.pi/2)
        add('door_leaf',(.3225,-.075,0))
        add('door_leaf',(.3225,3.075,0))
        for x in [0,1.5]:
            for y in [0,1.5]:add('roof_2m',(x,y,2.8))
        add('air_conditioner',(2.4,3.15,.4))
        if variant:
            # Authored furnishings in an open front courtyard, inside the same collision footprint.
            add('washing_machine',(.55,3.15,0))
            tris = [(xyz, (.27,.18,.16) if np.allclose(rgb,(.48,.49,.46)) else rgb)
                    for xyz,rgb in tris]
        save('building_'+str(variant),raster(tris,512,512,(256,300)),(256,300),'residential.blend')


if '--humanoid-only' in sys.argv or '--care-only' in sys.argv:
    RECORDS.update(json.loads((OUT/'manifest.json').read_text(encoding='utf-8'))['assets'])
    animate_pack('humanoid',['gray','brown'])
else:
    static_assets()
    animate_pack('humanoid',['gray','brown'])
    animate_pack('quadruped',['base'])
    animate_pack('flying',['base'])
sources={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in ROOT.glob('*.blend')}
(OUT/'manifest.json').write_text(json.dumps(dict(version=1,format='GSESPR01 RGBA8 premultiplied bottom-up',humanoid_shoulder_relax_degrees=35,source_hashes=sources,assets=RECORDS),ensure_ascii=False,indent=2),encoding='utf-8')
print('RUNTIME_EXPORT_COMPLETE',flush=True)
