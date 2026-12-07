"""Run with Blender 5.2 --background --python this_file. Asset authoring only."""
import bpy
import math
import json
from pathlib import Path
from mathutils import Vector, Quaternion

OUT = Path(__file__).resolve().parent
FPS = 30
manifest = {"version": 1, "units": "meters", "up": "+Z", "forward": "-Y",
            "runtime_export": "glTF 2.0 / GLB (+Y up after exporter conversion)",
            "style": "cold desaturated contemporary city, flat shaded low poly",
            "packs": {}, "materials": {}}


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.context.scene.render.fps = FPS
    bpy.context.scene.unit_settings.system = 'METRIC'
    bpy.context.scene.unit_settings.scale_length = 1


def material(name, color, roughness=.8, metallic=0):
    m = bpy.data.materials.new(name)
    m.diffuse_color = (*color, 1)
    m.use_nodes = True
    bs = m.node_tree.nodes.get('Principled BSDF')
    bs.inputs['Base Color'].default_value = (*color, 1)
    bs.inputs['Roughness'].default_value = roughness
    bs.inputs['Metallic'].default_value = metallic
    manifest['materials'][name] = {"base_color": list(color), "roughness": roughness, "metallic": metallic}
    return m


def palette():
    return {n: material(n, c, r, metal) for n, c, r, metal in [
        ('concrete', (.27,.30,.32), .93, 0), ('plaster', (.48,.49,.46), .9, 0),
        ('brick', (.27,.18,.16), .95, 0), ('asphalt', (.075,.09,.105), .98, 0),
        ('steel', (.17,.21,.24), .45, .65), ('glass', (.08,.17,.21), .23, .25),
        ('wood', (.26,.20,.15), .85, 0), ('bark', (.17,.15,.13), .98, 0),
        ('foliage', (.12,.21,.17), .96, 0), ('cloth_dark', (.075,.105,.14), .97, 0),
        ('cloth_gray', (.25,.29,.29), .95, 0), ('cloth_brown', (.28,.22,.18), .95, 0),
        ('skin', (.56,.43,.35), .85, 0), ('hair', (.055,.048,.044), .95, 0),
        ('eye', (.025,.033,.035), .5, 0), ('fur', (.23,.22,.20), .98, 0),
        ('feather', (.07,.085,.105), .9, 0), ('beak', (.32,.30,.23), .8, 0),
        ('white_enamel', (.61,.64,.63), .4, .1), ('lamp', (.70,.76,.66), .3, 0)]}


def finish(obj, name, mat):
    obj.name = name
    if mat:
        obj.data.materials.append(mat)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    for p in obj.data.polygons:
        p.use_smooth = False
    return obj


def box(name, pos, size, mat):
    bpy.ops.mesh.primitive_cube_add(size=1, location=pos)
    obj = bpy.context.object
    obj.scale = size
    return finish(obj, name, mat)


def ellipsoid(name, pos, size, mat):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=8, ring_count=4, radius=1, location=pos)
    obj = bpy.context.object
    obj.scale = size
    return finish(obj, name, mat)


def rod(name, a, b, radius, mat, radius2=None):
    a,b = Vector(a), Vector(b)
    delta = b-a
    bpy.ops.mesh.primitive_cone_add(vertices=8, radius1=radius,
        radius2=radius if radius2 is None else radius2, depth=delta.length, location=(a+b)/2)
    obj = bpy.context.object
    obj.rotation_mode = 'QUATERNION'
    obj.rotation_quaternion = Vector((0,0,1)).rotation_difference(delta)
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    return finish(obj, name, mat)


def skeleton(name, specs):
    bpy.ops.object.armature_add(enter_editmode=True)
    rig = bpy.context.object
    rig.name = name
    rig.data.edit_bones.remove(rig.data.edit_bones[0])
    for n,a,b,parent in specs:
        bone = rig.data.edit_bones.new(n)
        bone.head, bone.tail = a,b
        if parent:
            bone.parent = rig.data.edit_bones[parent]
    bpy.ops.object.mode_set(mode='OBJECT')
    rig.show_in_front = True
    rig['forward'] = '-Y'
    rig['socket_convention'] = 'bone local transform; all parts share rig-space origin'
    return rig


def skin(obj, rig, bone, slot):
    # Rigid weights intentionally preserve the faceted modular aesthetic.
    group = obj.vertex_groups.new(name=bone)
    group.add(list(range(len(obj.data.vertices))), 1, 'REPLACE')
    mod = obj.modifiers.new('SkeletalDeform', 'ARMATURE')
    mod.object = rig
    obj.parent = rig
    obj['slot'] = slot
    obj['compatible_rig'] = rig.name
    return obj


def alternate(obj):
    obj['variant_default'] = False
    obj.hide_render = True
    obj.hide_set(True)


def animate(rig, category):
    clips = [('bind_pose',1,False), ('idle',60,True), ('walk',30,True), ('run',20,True),
             ('turn_left',24,False), ('turn_right',24,False), ('attack',24,False), ('jump',36,False)]
    if category == 'flying':
        clips += [('fly',24,True), ('glide',48,True), ('takeoff',36,False), ('land',36,False)]
    rig.animation_data_create()
    records=[]
    for name, length, loop in clips:
        action = bpy.data.actions.new(category+'__'+name)
        action.use_fake_user = True
        rig.animation_data.action = action
        action['loop'] = loop
        action['root_motion'] = 'in_place; yaw-only turns; vertical jump trajectory'
        for f in sorted(set([1,length] + list(range(1,length+1,3)))):
            t = 0 if length == 1 else (f-1)/(length-1)
            phase = t*math.tau
            for p in rig.pose.bones:
                p.rotation_mode='XYZ'
                p.rotation_euler=(0,0,0)
                p.location=(0,0,0)
            def rot(n, x=0,y=0,z=0):
                if n in rig.pose.bones:
                    rig.pose.bones[n].rotation_euler=(x,y,z)
            def lift(v):
                rig.pose.bones['root'].location.y=v
            def world_axis(n, axis, angle):
                rest = rig.data.bones[n].matrix_local.to_quaternion()
                q = rest.inverted() @ Quaternion(axis, angle) @ rest
                rig.pose.bones[n].rotation_euler = q.to_euler('XYZ')
            if name == 'idle':
                rot('spine', .025*math.sin(phase))
                rot('neck', .035*math.sin(phase))
            if name in ('walk','run'):
                amp=.42 if name=='walk' else .8
                if category=='humanoid':
                    for side,sign in [('L',1),('R',-1)]:
                        s=math.sin(phase)*sign
                        rot('thigh.'+side,amp*s)
                        rot('shin.'+side,-max(0,-s)*amp*1.25)
                        rot('upper_arm.'+side,-amp*s*.75)
                        rot('forearm.'+side,-.2-abs(s)*.25)
                    lift(abs(math.sin(phase))*(.025 if name=='walk' else .065))
                    rot('spine',.06 if name=='walk' else .17)
                elif category=='quadruped':
                    for limb,offset in [('front.L',0),('front.R',math.pi),
                                        ('hind.L',math.pi if name=='walk' else .5),
                                        ('hind.R',0 if name=='walk' else math.pi+.5)]:
                        s=math.sin(phase+offset)
                        rot(limb,amp*s)
                        rot(limb+'.lower',-max(0,-s)*amp)
                    lift(abs(math.sin(phase))*(.018 if name=='walk' else .065))
                    rot('tail',0,0,.12*math.sin(phase))
                else:
                    rot('leg.L', .45*math.sin(phase))
                    rot('leg.R',-.45*math.sin(phase))
                    lift(abs(math.sin(phase))*.025)
            if name.startswith('turn_'):
                # root is vertical, local Y is world Z.
                rot('root',y=(1 if name=='turn_left' else -1)*math.pi*.5*(t*t*(3-2*t)))
                rot('neck',0,0,.12*math.sin(math.pi*t))
            if name=='attack':
                hit=math.sin(math.pi*t)**2
                if category=='humanoid':
                    rot('upper_arm.R',-1.8*hit,0,-.25*hit)
                    rot('forearm.R',-.6*hit)
                    rot('spine',.15*hit,0,-.2*hit)
                else:
                    rot('neck',.65*hit)
                    rot('jaw',.4*hit)
                    lift(.06*hit)
            if name=='jump':
                lift(.6*4*t*(1-t))
                if category=='humanoid':
                    for s in ['L','R']:
                        rot('thigh.'+s,-.4*math.sin(math.pi*t))
                        rot('shin.'+s,-.65*math.sin(math.pi*t))
                else:
                    rot('spine',.1*math.sin(math.pi*t))
            if category=='flying':
                if name in ('fly','takeoff','land','jump'):
                    flap=math.sin(phase*(2 if name in ('takeoff','land') else 1))
                    for side,sign in [('L',1),('R',-1)]:
                        world_axis('wing.'+side,(0,1,0),sign*(.18+.65*flap))
                        world_axis('wingtip.'+side,(0,1,0),sign*.3*math.sin(phase-.6))
                    if name=='fly': lift(.04*math.sin(phase))
                    if name=='takeoff': lift(.8*(t*t*(3-2*t)))
                    if name=='land': lift(.8*(1-t*t*(3-2*t)))
                if name=='glide':
                    world_axis('wing.L',(0,1,0),.12+.035*math.sin(phase))
                    world_axis('wing.R',(0,1,0),-.12-.035*math.sin(phase))
                if name in ('fly','glide','takeoff','land'):
                    rot('leg.L',-.6); rot('leg.R',-.6)
            for p in rig.pose.bones:
                p.keyframe_insert('rotation_euler',frame=f,group=p.name)
                p.keyframe_insert('location',frame=f,group=p.name)
        rig.animation_data.action = None
        track=rig.animation_data.nla_tracks.new()
        track.name=name
        strip=track.strips.new(name,1,action)
        strip.action_frame_start=1
        strip.action_frame_end=max(2,length)
        records.append({"name":name,"frames":[1,length],"seconds":(length-1)/FPS,
                        "loop":loop,"events":({'contact_L':0,'contact_R':.5} if name in ('walk','run') else
                                               {'hit':.5} if name=='attack' else {})})
    for p in rig.pose.bones:
        p.rotation_euler=(0,0,0); p.location=(0,0,0)
    for track in rig.animation_data.nla_tracks:
        track.mute = True
    bpy.context.scene.frame_start=1
    bpy.context.scene.frame_end=60
    bpy.context.scene.frame_set(1)
    return records


def save(name, rig=None, clips=None):
    meshes=[o for o in bpy.context.scene.objects if o.type=='MESH']
    manifest['packs'][name] = {"blend":name+'.blend',"glb":name+'.glb',
        "mesh_parts":[{"name":o.name,"vertices":len(o.data.vertices),
                       "triangles":sum(len(p.vertices)-2 for p in o.data.polygons),
                       "slot":o.get('slot','static'),"default":not o.hide_render} for o in meshes],
        "rig":rig.name if rig else None,"clips":clips or []}
    if rig:
        manifest['packs'][name]['bones']=[{"name":b.name,"parent":b.parent.name if b.parent else None,
            "head":list(b.head_local),"tail":list(b.tail_local)} for b in rig.data.bones]
    bpy.ops.wm.save_as_mainfile(filepath=str(OUT/(name+'.blend')))
    if rig:
        for track in rig.animation_data.nla_tracks:
            track.mute = False
    bpy.ops.export_scene.gltf(filepath=str(OUT/(name+'.glb')), export_format='GLB',
        use_visible=True, export_animations=bool(rig), export_animation_mode='NLA_TRACKS',
        export_force_sampling=True, export_yup=True, export_extras=True)
    if rig:
        variant_dir=OUT/'variants'
        variant_dir.mkdir(exist_ok=True)
        exports=[]
        for obj in meshes:
            if not obj.hide_render:
                continue
            bpy.ops.object.select_all(action='DESELECT')
            obj.hide_set(False)
            obj.hide_render=False
            obj.select_set(True)
            rig.select_set(True)
            path=variant_dir/(name+'__'+obj.name+'.glb')
            bpy.ops.export_scene.gltf(filepath=str(path),export_format='GLB',use_selection=True,
                export_animations=False,export_yup=True,export_extras=True)
            exports.append({'mesh':obj.name,'slot':obj['slot'],'file':str(path.relative_to(OUT)),
                            'replace':'disable existing meshes occupying the same anatomical slot/group'})
            obj.select_set(False)
            obj.hide_render=True
            obj.hide_set(True)
        manifest['packs'][name]['variant_files']=exports


def humanoid():
    reset(); m=palette()
    specs=[('root',(0,0,0),(0,0,.15),None),('pelvis',(0,0,.92),(0,0,1.05),'root'),
        ('spine',(0,0,1.05),(0,0,1.42),'pelvis'),('neck',(0,0,1.42),(0,0,1.55),'spine'),
        ('head',(0,0,1.55),(0,0,1.78),'neck')]
    for s,sign in [('L',1),('R',-1)]:
        specs += [('upper_arm.'+s,(sign*.23,0,1.4),(sign*.47,0,1.15),'spine'),
                  ('forearm.'+s,(sign*.47,0,1.15),(sign*.64,-.02,.98),'upper_arm.'+s),
                  ('hand.'+s,(sign*.64,-.02,.98),(sign*.7,-.02,.91),'forearm.'+s),
                  ('thigh.'+s,(sign*.11,0,.94),(sign*.11,0,.53),'pelvis'),
                  ('shin.'+s,(sign*.11,0,.53),(sign*.11,0,.12),'thigh.'+s),
                  ('foot.'+s,(sign*.11,0,.12),(sign*.11,-.18,.08),'shin.'+s)]
    rig=skeleton('human_v1',specs)
    def part(o,b,s): return skin(o,rig,b,s)
    part(ellipsoid('head_angular',(0,-.005,1.64),(.115,.105,.155),m['skin']),'head','head')
    part(ellipsoid('hair_short',(0,.015,1.745),(.122,.105,.066),m['hair']),'head','hair')
    for s,sign in [('L',1),('R',-1)]:
        part(box('eye_'+s,(sign*.043,-.102,1.67),(.025,.012,.015),m['eye']),'head','face')
        part(rod('sleeve_'+s,(sign*.23,0,1.4),(sign*.47,0,1.15),.084,m['cloth_dark'],.065),'upper_arm.'+s,'upper_clothes')
        part(rod('sleeve_lower_'+s,(sign*.47,0,1.15),(sign*.64,-.02,.98),.065,m['cloth_dark'],.045),'forearm.'+s,'upper_clothes')
        part(ellipsoid('hand_'+s,(sign*.68,-.02,.94),(.055,.045,.07),m['skin']),'hand.'+s,'hands')
        part(rod('trouser_upper_'+s,(sign*.11,0,.94),(sign*.11,0,.53),.10,m['cloth_gray'],.075),'thigh.'+s,'lower_clothes')
        part(rod('trouser_lower_'+s,(sign*.11,0,.53),(sign*.11,0,.12),.075,m['cloth_gray'],.055),'shin.'+s,'lower_clothes')
        part(box('shoe_'+s,(sign*.11,-.065,.075),(.14,.28,.15),m['cloth_dark']),'foot.'+s,'feet')
    part(box('pelvis',(0,0,.95),(.35,.22,.18),m['cloth_gray']),'pelvis','pelvis')
    part(box('jacket_torso',(0,0,1.225),(.43,.25,.39),m['cloth_dark']),'spine','upper_clothes')
    part(rod('neck',(0,0,1.42),(0,0,1.55),.052,m['skin']),'neck','neck')
    part(box('jacket_zip',(0,-.13,1.225),(.018,.012,.36),m['steel']),'spine','upper_clothes')
    alternate(part(box('torso_variant_brown',(0,0,1.225),(.43,.25,.39),m['cloth_brown']),'spine','upper_clothes'))
    alternate(part(ellipsoid('head_variant_round',(0,-.005,1.64),(.124,.108,.15),m['skin']),'head','head'))
    alternate(part(ellipsoid('hair_variant_cropped',(0,.015,1.755),(.12,.102,.045),m['hair']),'head','hair'))
    # Unclothed torso is a replacement, not overlapping default clothing.
    alternate(part(box('body_torso_base',(0,0,1.225),(.38,.20,.37),m['skin']),'spine','body'))
    import sys
    sys.path.insert(0, str(OUT))
    from add_care_animations import create_care_clips
    save('humanoid',rig,animate(rig,'humanoid') + create_care_clips(rig))


def animal(flying=False):
    reset(); m=palette()
    cat='flying' if flying else 'quadruped'
    if flying:
        specs=[('root',(0,0,0),(0,0,.1),None),('spine',(0,.08,.28),(0,-.1,.38),'root'),
               ('neck',(0,-.1,.38),(0,-.22,.47),'spine'),('head',(0,-.22,.47),(0,-.3,.49),'neck'),
               ('jaw',(0,-.29,.46),(0,-.39,.45),'head'),('tail',(0,.12,.32),(0,.36,.32),'spine')]
        for s,sg in [('L',1),('R',-1)]:
            specs += [('wing.'+s,(sg*.08,0,.34),(sg*.32,.03,.34),'spine'),
                      ('wingtip.'+s,(sg*.32,.03,.34),(sg*.62,.10,.34),'wing.'+s),
                      ('leg.'+s,(sg*.055,.02,.26),(sg*.055,.04,.07),'spine')]
    else:
        specs=[('root',(0,0,0),(0,0,.12),None),('spine',(0,.26,.55),(0,-.25,.61),'root'),
               ('neck',(0,-.25,.61),(0,-.4,.72),'spine'),('head',(0,-.4,.72),(0,-.58,.72),'neck'),
               ('jaw',(0,-.43,.68),(0,-.65,.66),'head'),('tail',(0,.32,.58),(0,.68,.65),'spine')]
        for kind,y in [('front',-.23),('hind',.24)]:
            for s,sg in [('L',1),('R',-1)]:
                n=kind+'.'+s
                specs += [(n,(sg*.13,y,.55),(sg*.13,y+.04,.28),'spine'),
                          (n+'.lower',(sg*.13,y+.04,.28),(sg*.13,y,.07),n)]
    rig=skeleton(cat+'_v1',specs)
    def part(o,b,s): return skin(o,rig,b,s)
    if flying:
        part(ellipsoid('bird_body',(0,0,.32),(.105,.20,.12),m['feather']),'spine','body')
        part(ellipsoid('bird_head',(0,-.25,.47),(.075,.085,.075),m['feather']),'head','head')
        part(rod('beak',(0,-.31,.47),(0,-.42,.46),.04,m['beak'],0),'jaw','beak')
        part(box('tail',(0,.27,.32),(.13,.26,.025),m['feather']),'tail','tail')
        for s,sg in [('L',1),('R',-1)]:
            part(ellipsoid('eye_'+s,(sg*.066,-.28,.49),(.012,.012,.012),m['beak']),'head','face')
            part(ellipsoid('wing_'+s,(sg*.22,.035,.34),(.17,.14,.025),m['feather']),'wing.'+s,'wings')
            for i in range(4):
                part(box('flight_feather_'+s+str(i),(sg*(.4+i*.055),.055+i*.026,.34),(.052,.20-i*.025,.018),m['feather']),'wingtip.'+s,'wings')
            part(rod('leg_'+s,(sg*.055,.02,.26),(sg*.055,.04,.07),.012,m['beak']),'leg.'+s,'legs')
            part(box('foot_'+s,(sg*.055,-.005,.04),(.06,.13,.025),m['beak']),'leg.'+s,'feet')
        alternate(part(ellipsoid('body_variant_gray',(0,0,.32),(.115,.20,.13),m['cloth_gray']),'spine','body'))
    else:
        part(ellipsoid('dog_body',(0,.015,.55),(.19,.38,.21),m['fur']),'spine','body')
        part(rod('neck',(0,-.24,.57),(0,-.4,.72),.12,m['fur'],.10),'neck','neck')
        part(ellipsoid('dog_head',(0,-.45,.73),(.12,.16,.13),m['fur']),'head','head')
        part(box('muzzle',(0,-.61,.70),(.13,.17,.09),m['fur']),'jaw','muzzle')
        part(box('nose',(0,-.70,.72),(.09,.025,.05),m['eye']),'head','face')
        for s,sg in [('L',1),('R',-1)]:
            part(rod('ear_'+s,(sg*.075,-.39,.8),(sg*.09,-.38,.95),.055,m['fur'],0),'head','ears')
            part(ellipsoid('eye_'+s,(sg*.105,-.51,.77),(.016,.018,.016),m['eye']),'head','face')
        for kind,y in [('front',-.23),('hind',.24)]:
            for s,sg in [('L',1),('R',-1)]:
                n=kind+'.'+s
                part(rod(n,(sg*.13,y,.55),(sg*.13,y+.04,.28),.065,m['fur'],.04),n,'legs')
                part(rod(n+'_lower',(sg*.13,y+.04,.28),(sg*.13,y,.07),.04,m['fur'],.026),n+'.lower','legs')
                part(box(n+'_paw',(sg*.13,y-.025,.055),(.085,.14,.08),m['fur']),n+'.lower','feet')
        part(rod('tail',(0,.32,.58),(0,.68,.65),.05,m['fur'],.018),'tail','tail')
        alternate(part(ellipsoid('body_variant_dark',(0,.015,.55),(.19,.38,.21),m['cloth_dark']),'spine','body'))
        alternate(part(rod('tail_variant_short',(0,.32,.58),(0,.47,.64),.05,m['fur'],.025),'tail','tail'))
    save(cat,rig,animate(rig,cat))


def static_pack(environment=False):
    reset(); m=palette()
    assets=[]
    def asset(name, index, make, grid=.1):
        before=set(bpy.context.scene.objects)
        make()
        objects=[o for o in bpy.context.scene.objects if o not in before]
        bpy.ops.object.empty_add(type='PLAIN_AXES',location=(0,0,0))
        root=bpy.context.object; root.name='module__'+name
        root['snap_grid_m']=grid
        for obj in objects: obj.parent=root
        root.location=(index%5*4,index//5*4,0)
        assets.append({"name":name,"root":root.name,"assembly_origin":"root local (0,0,0)","snap_grid_m":grid})
    if not environment:
        asset('wall_solid_2m',0,lambda:box('wall',(1,0,1.4),(2,.16,2.8),m['plaster']))
        def window():
            box('sill',(1,0,.4),(2,.16,.8),m['concrete'])
            box('lintel',(1,0,2.5),(2,.16,.6),m['plaster'])
            for x in [.15,1.85]: box('pier',(x,0,1.5),(.3,.16,1.4),m['plaster'])
            box('window_glass',(1,.01,1.5),(1.4,.04,1.4),m['glass'])
            for x in [.3,1,1.7]:box('frame',(x,-.03,1.5),(.045,.07,1.4),m['steel'])
        asset('wall_window_2m',1,window)
        def doorway():
            for x in [.2,1.8]:box('jamb',(x,0,1.4),(.4,.16,2.8),m['concrete'])
            box('lintel',(1,0,2.5),(1.2,.16,.6),m['concrete'])
        asset('wall_doorway_2m',2,doorway)
        asset('door_leaf',3,lambda:box('door',(.57,0,1.08),(1.14,.07,2.16),m['wood']))
        asset('floor_2m',4,lambda:box('floor',(1,1,-.08),(2,2,.16),m['wood']))
        asset('roof_2m',5,lambda:box('roof',(1,1,.08),(2,2,.16),m['concrete']))
        def table():
            box('top',(0,0,.74),(1.1,.65,.06),m['wood'])
            for x in [-.46,.46]:
                for y in [-.24,.24]:box('leg',(x,y,.35),(.06,.06,.7),m['steel'])
        asset('table',6,table)
        def chair():
            box('seat',(0,0,.43),(.43,.43,.05),m['wood'])
            box('back',(0,.2,.72),(.43,.05,.5),m['wood'])
            for x in [-.17,.17]:
                for y in [-.17,.17]:box('leg',(x,y,.21),(.04,.04,.42),m['steel'])
        asset('chair',7,chair)
        asset('cabinet_base',8,lambda:box('cabinet',(0,0,.42),(.6,.55,.84),m['wood']))
        asset('cabinet_door',9,lambda:box('cabinet_door',(.29,0,.41),(.58,.035,.8),m['wood']))
        def fridge():
            box('body',(0,0,.87),(.65,.65,1.74),m['white_enamel'])
            box('freezer',(0,-.34,1.43),(.61,.035,.52),m['white_enamel'])
            box('door',(0,-.34,.58),(.61,.035,1.08),m['white_enamel'])
            box('handle',(.23,-.38,.99),(.03,.04,.28),m['steel'])
        asset('refrigerator',10,fridge)
        def washer():
            box('body',(0,0,.43),(.6,.6,.86),m['white_enamel'])
            o=ellipsoid('drum_window',(0,-.31,.40),(.21,.025,.21),m['glass'])
            box('panel',(0,-.315,.76),(.53,.025,.10),m['steel'])
        asset('washing_machine',11,washer)
        def stove():
            box('oven',(0,0,.43),(.6,.6,.86),m['steel'])
            box('oven_glass',(0,-.31,.41),(.48,.02,.4),m['glass'])
            for x in [-.15,.15]:
                for y in [-.15,.15]:rod('burner',(x,y,.86),(x,y,.88),.09,m['eye'])
        asset('stove',12,stove)
        asset('bed_frame',13,lambda:box('frame',(0,0,.18),(1,2,.36),m['wood']))
        asset('mattress',14,lambda:box('mattress',(0,0,.12),(.96,1.95,.24),m['cloth_gray']))
        asset('pillow',15,lambda:ellipsoid('pillow',(0,0,.08),(.32,.2,.08),m['white_enamel']))
        asset('mug',16,lambda:rod('mug',(0,0,0),(0,0,.12),.045,m['white_enamel']),.01)
        asset('bottle',17,lambda:(rod('body',(0,0,0),(0,0,.20),.04,m['glass']),rod('neck',(0,0,.20),(0,0,.28),.018,m['glass'])),.01)
        asset('cardboard_box',18,lambda:box('box',(0,0,.2),(.5,.4,.4),m['wood']))
        asset('air_conditioner',19,lambda:(box('body',(0,0,.28),(.8,.3,.56),m['white_enamel']),ellipsoid('fan',(0,-.16,.28),(.21,.02,.21),m['steel'])))
    else:
        asset('tree_trunk',0,lambda:(rod('trunk',(0,0,0),(0,0,2.7),.14,m['bark'],.07),rod('branch',(0,0,1.8),(.65,0,2.7),.065,m['bark'],.025)))
        asset('tree_crown',1,lambda:(ellipsoid('crown',(0,0,.6),(.85,.7,.9),m['foliage']),ellipsoid('crown_side',(.5,0,.35),(.6,.6,.65),m['foliage'])))
        asset('tree_guard',2,lambda:box('guard',(0,0,.025),(1.2,1.2,.05),m['steel']))
        def lamp():
            rod('pole',(0,0,0),(0,0,4),.065,m['steel'],.045)
            rod('arm',(0,0,4),(.7,0,4),.045,m['steel'])
            box('housing',(.7,0,3.96),(.5,.22,.12),m['steel'])
            box('light',(.7,0,3.89),(.42,.18,.025),m['lamp'])
        asset('street_lamp',3,lamp)
        asset('wall_lamp',4,lambda:(box('bracket',(0,0,.15),(.15,.1,.3),m['steel']),box('diffuser',(0,-.08,.15),(.12,.08,.22),m['lamp'])))
        asset('sidewalk_2m',5,lambda:box('paving',(1,1,-.08),(2,2,.16),m['concrete']))
        asset('road_2m',6,lambda:box('asphalt',(1,1,-.04),(2,2,.08),m['asphalt']))
        asset('curb_2m',7,lambda:box('curb',(1,0,.08),(2,.18,.16),m['concrete']))
        asset('bollard',8,lambda:rod('post',(0,0,0),(0,0,.85),.07,m['steel']))
        asset('facade_brick_2m',9,lambda:box('brick_wall',(1,0,1.4),(2,.16,2.8),m['brick']))
        asset('facade_concrete_2m',10,lambda:box('concrete_wall',(1,0,1.4),(2,.16,2.8),m['concrete']))
        asset('facade_metal_2m',11,lambda:box('metal_wall',(1,0,1.4),(2,.10,2.8),m['steel']))
        asset('facade_glass_2m',12,lambda:box('glass_panel',(1,0,1.4),(2,.06,2.8),m['glass']))
    name='environment' if environment else 'residential'
    save(name)
    manifest['packs'][name]['assemblies']=assets


humanoid()
animal()
animal(True)
static_pack()
static_pack(True)
manifest['animation_blending']={
    'fps':FPS,'rotation_interpolation':'shortest-path quaternion SLERP after sampling local bone transforms',
    'locomotion':{'idle_walk_blend_seconds':.18,'walk_run_blend_seconds':.22,
        'walk_run_phase_sync':'normalize cycle to 0..1; align left/right contacts at 0 and 0.5',
        'speeds_mps':{'humanoid':{'walk':1.4,'run':4.0},'quadruped':{'walk':1.0,'run':3.5},'flying':{'walk':.45,'run':.9,'fly':4.0}}},
    'turn':{'clips':['turn_left','turn_right'],'angle_degrees':90,'blend_seconds':.15,
        'root_yaw_policy':'apply sampled root yaw OR controller yaw; never both',
        'moving_turn':'blend locomotion and turn pose; apply controller yaw; remove clip root yaw',
        'reference':'bind_pose, shared rest skeleton'},
    'attack':{'blend_in_seconds':.10,'blend_out_seconds':.18,'hit_normalized_time':.5,
        'humanoid_upper_body_mask':['spine','neck','head','upper_arm.L','forearm.L','hand.L','upper_arm.R','forearm.R','hand.R'],
        'mask_rule':'use local bone overrides over locomotion; root/pelvis/legs remain locomotion'},
    'jump':{'blend_seconds':.12,'takeoff':0,'apex':.5,'land':1,
        'root_z_policy':'preview trajectory only; when gameplay supplies height remove root Z to avoid double motion'},
    'flight':{'takeoff_to_fly_blend_seconds':.16,'fly_glide_blend_seconds':.25,'glide_land_blend_seconds':.20,
        'height_continuity':'carry end altitude into fly/glide; land starts at 0.8m preview offset; controller owns real altitude'},
    'limitations':['prototype authored keyframes; no IK or automatic foot locking',
        'gait phase markers are nominal; retime and foot-lock for final movement speeds',
        'Euler curves in Blender; runtime should sample to quaternion before blending']}
(OUT/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
print('CITY_MODULAR_ASSETS_COMPLETE', OUT)
