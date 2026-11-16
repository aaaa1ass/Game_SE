"""Create resource contact previews in Blender; does not run the game."""
import bpy
from pathlib import Path
from mathutils import Vector

root=Path(__file__).resolve().parent
target=root/'previews'
target.mkdir(exist_ok=True)
for name in ['humanoid','quadruped','flying','residential','environment','dwelling_example']:
    bpy.ops.wm.open_mainfile(filepath=str(root/(name+'.blend')))
    scene=bpy.context.scene
    scene.render.engine='CYCLES'
    scene.cycles.samples=16
    scene.render.resolution_x=1000
    scene.render.resolution_y=750
    scene.render.resolution_percentage=100
    scene.world=bpy.data.worlds.new('PreviewWorld')
    scene.world.use_nodes=True
    scene.world.node_tree.nodes['Background'].inputs[0].default_value=(.13,.16,.20,1)
    scene.world.node_tree.nodes['Background'].inputs[1].default_value=.5
    points=[o.matrix_world@Vector(c) for o in scene.objects if o.type=='MESH' and not o.hide_render for c in o.bound_box]
    lo=Vector(tuple(min(p[i] for p in points) for i in range(3)))
    hi=Vector(tuple(max(p[i] for p in points) for i in range(3)))
    center=(lo+hi)/2
    span=max(hi-lo)
    bpy.ops.object.camera_add(location=center+Vector((1,-1.7,1.1))*max(span,1.8))
    cam=bpy.context.object
    cam.rotation_euler=(center-cam.location).to_track_quat('-Z','Y').to_euler()
    cam.data.type='ORTHO'
    basis=cam.rotation_euler.to_matrix().transposed()
    cp=[basis@(p-center) for p in points]
    # Blender ortho_scale is horizontal camera width for landscape renders.
    w=max(p.x for p in cp)-min(p.x for p in cp)
    h=max(p.y for p in cp)-min(p.y for p in cp)
    cam.data.ortho_scale=max(w,h*1000/750)*1.18
    scene.camera=cam
    for offset,energy,size in [((1,-2,3),700,4),((-2,0,2),400,3)]:
        bpy.ops.object.light_add(type='AREA',location=center+Vector(offset)*max(span,2))
        light=bpy.context.object
        light.data.energy=energy*max(span,2)**2
        light.data.shape='DISK';light.data.size=size*max(span,2)
        light.rotation_euler=(center-light.location).to_track_quat('-Z','Y').to_euler()
    scene.render.filepath=str(target/(name+'.png'))
    bpy.ops.render.render(write_still=True)
print('PREVIEWS_COMPLETE')
