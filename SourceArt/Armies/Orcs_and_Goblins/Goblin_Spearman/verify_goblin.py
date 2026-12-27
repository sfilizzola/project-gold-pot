"""Read-only Blender scene checks. Run in background on a saved copy. Writes a JSON report only."""
import bpy, json, os, sys
from pathlib import Path
import bmesh
from mathutils.bvhtree import BVHTree
S=bpy.context.scene
rig=bpy.data.objects['Armature']
ad=rig.data
ad.pose_position='POSE'
prefix=sys.argv[sys.argv.index('--')+1] if '--' in sys.argv else 'Goblin_Spearman'
weapon='Spear'
ignore={'hand_r','grip_r'}
collections=[bpy.data.collections['LOD'+str(i)] for i in range(4)]
models=[(bpy.data.objects['SK_'+prefix+'_LOD'+str(i)],bpy.data.objects[weapon+'_LOD'+str(i)]) for i in range(4)]
def show(i):
 for j,c in enumerate(collections):c.hide_viewport=c.hide_render=j!=i
 bpy.context.view_layer.update()
stem='A_'+prefix+'_'
acts={a.name[len(stem):]:(a,a.slots[0],int(a.frame_end-1)) for a in bpy.data.actions if a.name.startswith(stem)}
assert set(acts)>={'Idle','Walk','Run','Guard','Hit','Death','Thrust','Throw'}
assert S.render.fps==30 and abs(S.unit_settings.scale_length-.01)<1e-6
def pose(n,f):
 ac,slot,length=acts[n];rig.animation_data.action=ac;rig.animation_data.action_slot=slot;S.frame_end=length+1;S.frame_set(f)
for track in rig.animation_data.nla_tracks:track.mute=True
from collections import Counter
import json
report={}
for i,(body,spear) in enumerate(models):
 show(i)
 report[i]=di={}
 for o in [body,spear]:
  bm=bmesh.new();bm.from_mesh(o.data)
  assert all(e.is_manifold and e.is_contiguous for e in bm.edges)
  bm.free()
  assert all(abs(sum(g.weight for g in v.groups)-1)<1e-5 for v in o.data.vertices)
  assert all(g.name in ad.bones for g in o.vertex_groups)
  me=o.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
  di[o.name]=[len(me.vertices),len(me.polygons),max(len(v.groups) for v in o.data.vertices),round(min(f.area for f in me.polygons),5)]
  assert all(len(p.vertices)==3 and p.area>1e-6 for p in me.polygons)
 group=[body.vertex_groups[max(v.groups,key=lambda x:x.weight).group].name for v in body.data.vertices]
 dg=bpy.context.evaluated_depsgraph_get()
 af=[tuple(p.vertices) for p in spear.evaluated_get(dg).data.polygons]
 for name,(ac,slot,num) in acts.items():
  hits=Counter();low=999;foot=0;bad=[];delta=0
  bf=[tuple(p.vertices) for p in body.evaluated_get(dg).data.polygons if group[p.vertices[0]] not in ignore]
  fists=[tuple(p.vertices) for p in body.evaluated_get(dg).data.polygons if group[p.vertices[0]]=='hand_l']
  rest=[p for p in bf if group[p[0]] not in ['hand_l','lowerarm_l']]
  clenched=Counter()
  hand_faces=[[tuple(p.vertices) for p in body.evaluated_get(dg).data.polygons if group[p.vertices[0]]==bone] for bone in ('hand_r','grip_r')]
  for f in range(1,num+2):
   pose(name,f);dg=bpy.context.evaluated_depsgraph_get()
   bp=[v.co.copy() for v in body.evaluated_get(dg).data.vertices];ap=[v.co+spear.location for v in spear.evaluated_get(dg).data.vertices]
   if f==1:first=bp+ap
   if f==num+1:delta=max((p-q).length for p,q in zip(first,bp+ap))
   floor=min(p.z for p in bp+ap);low=min(low,floor);foot=max(foot,abs(min(p.z for p in bp)))
   if floor<-.05:bad.append(f)
   bv=BVHTree.FromPolygons(bp,bf,all_triangles=True);av=BVHTree.FromPolygons(ap,af,all_triangles=True)
   hit=set(group[bf[y][0]] for x,y in av.overlap(bv))
   hits.update(hit)
   if i<2:
    palm,fingers=[BVHTree.FromPolygons(bp,t,all_triangles=True) for t in hand_faces]
    assert fingers.overlap(palm),(i,name,f,'detached fingers')
    if name!='Throw' or f<=26 or f>=42:
     assert fingers.overlap(av) and palm.overlap(av),(i,name,f,'missing shaft contact')
    elif f<38:
     assert not fingers.overlap(av) and not palm.overlap(av),(i,name,f,'spear still in hand')
   fv,rv=[BVHTree.FromPolygons(bp,t,all_triangles=True) for t in (fists,rest)]
   clenched.update(set(group[rest[y][0]] for x,y in fv.overlap(rv)))
   if hit and i==0:print('contact',name,f,hit)
  assert not clenched, (i,name,clenched)
  di[name]=[dict(hits),round(low,3),round(foot,3),round(delta,5),bad]
  print(i,name,di[name])
for i,di in report.items():
 for name in acts:
  contacts,floor,gap,delta,bad=di[name]
  di[name]=dict(empty_hand_contacts_excluding_forearm={},weapon_contacts_by_region_frames=contacts,min_world_z_cm=floor,max_body_ground_distance_cm=gap,first_last_max_delta_cm=delta,below_ground_frames=bad)
 for o in models[i]:
  vertices,tris,influences,area=di[o.name]
  assert influences<=4 and len(o.data.materials)==1 and o.data.color_attributes.get('Color')
  di[o.name]=dict(vertices=vertices,triangles=tris,max_influences=influences,min_triangle_area_cm2=area)
for f in range(1,52):
 pose('Throw',f)
 grip=rig.pose.bones['hand_r'].head
 tool=rig.pose.bones['spear_r']
 if f==26:origin=grip.copy()
 if f<=26 or f>=42:
  assert (tool.head-grip).length<.001 and abs(tool.scale.x-1)<.001
 elif f<38:
  from mathutils import Vector
  t=(f-26)/30
  assert (tool.head-origin-Vector((0,-1320*t,233*t-490.5*t*t))).length<.002
  assert (tool.tail-tool.head).normalized().dot(Vector((0,-1320,233-981*t)).normalized())>.9999
 else:assert tool.scale.x<.001
for di in report.values():
 di['Throw'].update(release_frame=26,flight_last_visible=37,rearmed=42)
target=Path(bpy.data.filepath).with_suffix('.checks.json')
target.write_text(json.dumps(report,indent=2))
for di in report.values():
 for name in acts:
  r=di[name]
  assert not r['weapon_contacts_by_region_frames'] and not r['below_ground_frames'],(name,r)
  if name in ['Idle','Guard','Walk','Run']:assert r['first_last_max_delta_cm']<.01
print('PASS',target)
show(0)
for clip,stance in [('Walk',16),('Run',7)]:
 for side,offset in [('r',0),('l',acts[clip][2]//2)]:
  heel=[]
  for f in range(1+offset,2+stance+offset):
   pose(clip,f)
   heel.append(rig.pose.bones['foot_'+side].head.y)
  print(clip,side,'stance displacement cm',heel[-1]-heel[0])
  assert all(b>a for a,b in zip(heel,heel[1:]))
assert report[0]['Run']['max_body_ground_distance_cm']>1
print('Grip and gait checks passed')
