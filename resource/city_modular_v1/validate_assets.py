"""Validate Blender rigs and exported GLB structure; writes a local asset report."""
import bpy
import struct
import json
import math
from pathlib import Path

root=Path(__file__).resolve().parent
manifest=json.loads((root/'manifest.json').read_text(encoding='utf-8'))
report={'scope':'resource structures and sampled pose evaluation; no game execution','files':[], 'rigs':[]}
for path in sorted(root.rglob('*.glb')):
    data=path.read_bytes()
    magic,version,length=struct.unpack_from('<4sII',data)
    assert magic==b'glTF' and version==2 and length==len(data),path
    size,kind=struct.unpack_from('<II',data,12)
    assert kind==0x4e4f534a,path
    doc=json.loads(data[20:20+size])
    for node in doc.get('nodes',[]):
        if 'skin' in node:assert node['skin']<len(doc.get('skins',[]))
        if 'mesh' in node:assert node['mesh']<len(doc.get('meshes',[]))
    for anim in doc.get('animations',[]):
        assert anim['channels'] and anim['samplers'],(path,anim['name'])
    report['files'].append({'file':str(path.relative_to(root)), 'bytes':len(data),
        'meshes':len(doc.get('meshes',[])),'skins':len(doc.get('skins',[])),
        'clips':[a['name'] for a in doc.get('animations',[])]})
for name in ['humanoid','quadruped','flying']:
    bpy.ops.wm.open_mainfile(filepath=str(root/(name+'.blend')))
    rig=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE')
    meshes=[o for o in bpy.context.scene.objects if o.type=='MESH']
    for obj in meshes:
        assert any(m.type=='ARMATURE' and m.object==rig for m in obj.modifiers),obj.name
        for v in obj.data.vertices:
            assert abs(sum(g.weight for g in v.groups)-1)<1e-5,obj.name
    tracks=list(rig.animation_data.nla_tracks)
    expected={c['name'] for c in manifest['packs'][name]['clips']}
    assert {t.name for t in tracks}==expected
    for track in tracks:
        for t in tracks:t.mute=t!=track
        end=int(track.strips[0].frame_end)
        for frame in [1,max(1,end//2),end]:
            bpy.context.scene.frame_set(frame)
            for bone in rig.pose.bones:
                assert all(math.isfinite(v) for row in bone.matrix for v in row),(name,track.name)
    report['rigs'].append({'file':name+'.blend','bones':len(rig.data.bones),
        'weighted_parts':len(meshes),'clips':len(tracks),'sampled_poses':len(tracks)*3})
report['status']='passed'
(root/'validation.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('ASSET_STRUCTURE_VALIDATION_PASSED')
