"""Assemble existing authored modules into a small contemporary dwelling."""
import bpy
import math
import json
from pathlib import Path

root=Path(__file__).resolve().parent
bpy.ops.wm.open_mainfile(filepath=str(root/'residential.blend'))
bpy.context.preferences.filepaths.save_version=0
sources={o.name.removeprefix('module__'):o for o in bpy.context.scene.objects if o.type=='EMPTY'}
original=list(bpy.context.scene.objects)
recipe=[]
def place(part,location,angle=0):
    src=sources[part]
    holder=src.copy()
    holder.name='home__'+part
    bpy.context.collection.objects.link(holder)
    holder.location=location
    holder.rotation_euler.z=math.radians(angle)
    for child in src.children:
        obj=child.copy()
        bpy.context.collection.objects.link(obj)
        obj.parent=holder
        obj.matrix_parent_inverse=child.matrix_parent_inverse.copy()
    recipe.append({'part':part,'position_m':location,'yaw_degrees':angle})
for x in [0,2]:
    for y in [0,2]:place('floor_2m',(x,y,0))
for x in [0,2]:place('wall_window_2m',(x,4,0))
for y in [0,2]:place('wall_solid_2m',(0,y,0),90)
place('wall_solid_2m',(4,2,0),90)
place('wall_doorway_2m',(4,0,0),90)
place('door_leaf',(4.1,.43,0),90)
place('table',(1.15,1.4,0))
place('chair',(1.15,.8,0))
place('chair',(1.15,2,0),180)
place('bed_frame',(3.25,2.75,0))
place('mattress',(3.25,2.75,.36))
place('pillow',(3.25,3.45,.60))
place('refrigerator',(.5,3.5,0))
place('stove',(1.2,3.5,0))
place('cabinet_base',(1.9,3.5,0))
place('cabinet_door',(1.61,3.205,0))
place('mug',(1.0,1.4,.77))
place('bottle',(1.4,1.4,.77))
for obj in original:bpy.data.objects.remove(obj,do_unlink=True)
bpy.ops.wm.save_as_mainfile(filepath=str(root/'dwelling_example.blend'))
bpy.ops.export_scene.gltf(filepath=str(root/'dwelling_example.glb'),export_format='GLB',export_animations=False,export_extras=True)
(root/'dwelling_recipe.json').write_text(json.dumps({'units':'meters','roof':'omitted for cutaway visibility','modules':recipe},indent=2),encoding='utf-8')
print('DWELLING_ASSEMBLED')
