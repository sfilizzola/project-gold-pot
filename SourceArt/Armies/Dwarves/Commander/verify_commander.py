"""Read-only Blender scene checks. Run in background on a saved copy. Writes a JSON report only."""
import bpy, json, os, sys
from pathlib import Path
import bmesh
from mathutils.bvhtree import BVHTree
S=bpy.context.scene
rig=bpy.data.objects['Armature']
ad=rig.data
ad.pose_position='POSE'
prefix=sys.argv[sys.argv.index('--')+1] if '--' in sys.argv else 'Commander'
weapon='Greataxe'
ignore={'hand_l'}
collections=[bpy.data.collections['LOD'+str(i)] for i in range(4)]
models=[(bpy.data.objects['SK_'+prefix+'_LOD'+str(i)],bpy.data.objects[weapon+'_LOD'+str(i)]) for i in range(4)]
def show(i):
 for j,c in enumerate(collections):c.hide_viewport=c.hide_render=j!=i
 bpy.context.view_layer.update()
stem='A_'+prefix+'_'
acts={a.name[len(stem):]:(a,a.slots[0],int(a.frame_end-1)) for a in bpy.data.actions if a.name.startswith(stem)}
assert set(acts)>={'Idle','Walk','Run','Guard','Hit','Death','Chop'}
assert S.render.fps==30 and abs(S.unit_settings.scale_length-.01)<1e-6
def pose(n,f):
 ac,slot,length=acts[n];rig.animation_data.action=ac;rig.animation_data.action_slot=slot;S.frame_end=length+1;S.frame_set(f)
from collections import Counter
import json
report={}
for i,(body,axe) in enumerate(models):
 show(i)
 report[i]=di={}
 for o in [body,axe]:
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
 weights=[{body.vertex_groups[j.group].name for j in v.groups} for v in body.data.vertices]
 tris=[tuple(p.vertices) for p in body.evaluated_get(dg).data.polygons]
 cf=[f for f in tris if any('cape' in weights[v] for v in f)]
 lf=[f for f in tris if any(any(n.startswith(('thigh','foot','calf')) for n in weights[v]) for v in f)]
 af=[tuple(p.vertices) for p in axe.evaluated_get(dg).data.polygons]
 for name,(ac,slot,num) in acts.items():
  hits=Counter();low=999;foot=0;bad=[];delta=0
  bf=[tuple(p.vertices) for p in body.evaluated_get(dg).data.polygons if group[p.vertices[0]] not in (ignore | {"hand_r"} if name in ["Guard","Chop"] else ignore)]
  for f in range(1,num+2):
   pose(name,f);dg=bpy.context.evaluated_depsgraph_get()
   bp=[v.co.copy() for v in body.evaluated_get(dg).data.vertices];ap=[v.co+axe.location for v in axe.evaluated_get(dg).data.vertices]
   if f==1:first=bp+ap
   if f==num+1:delta=max((p-q).length for p,q in zip(first,bp+ap))
   floor=min(p.z for p in bp+ap);low=min(low,floor);foot=max(foot,abs(min(p.z for p in bp)))
   if floor<-.05:bad.append(f)
   bv=BVHTree.FromPolygons(bp,bf,all_triangles=True);av=BVHTree.FromPolygons(ap,af,all_triangles=True)
   hit=set(group[bf[y][0]] for x,y in av.overlap(bv))
   if BVHTree.FromPolygons(bp,cf,all_triangles=True).overlap(BVHTree.FromPolygons(bp,lf,all_triangles=True)):hit.add('cape-leg')
   hits.update(hit)
   if hit and i==0:print('contact',name,f,hit)
  di[name]=[dict(hits),round(low,3),round(foot,3),round(delta,5),bad]
  print(i,name,di[name])
for i,di in report.items():
 for name in acts:
  contacts,floor,gap,delta,bad=di[name]
  di[name]=dict(weapon_contacts_by_region_frames=contacts,min_world_z_cm=floor,max_body_ground_distance_cm=gap,first_last_max_delta_cm=delta,below_ground_frames=bad)
 for o in models[i]:
  vertices,tris,influences,area=di[o.name]
  assert influences<=4 and len(o.data.materials)==1 and o.data.color_attributes.get('Color')
  di[o.name]=dict(vertices=vertices,triangles=tris,max_influences=influences,min_triangle_area_cm2=area)
target=Path(bpy.data.filepath).with_suffix('.checks.json')
target.write_text(json.dumps(report,indent=2))
for di in report.values():
 for name in acts:
  r=di[name]
  assert not r['weapon_contacts_by_region_frames'] and not r['below_ground_frames'],(name,r)
  if name in ['Idle','Guard','Walk','Run']:assert r['first_last_max_delta_cm']<.01
print('PASS',target)
show(0)
for clip,frames in [('Guard',range(1,62)),('Chop',range(11,37))]:
 errors=[]
 for f in frames:
  pose(clip,f)
  hand=rig.pose.bones['hand_r'];axe_bone=rig.pose.bones['axe_l']
  pos=hand.head+9*(hand.tail-hand.head).normalized()
  target=axe_bone.head-(52 if clip=="Chop" else 30)*(axe_bone.tail-axe_bone.head).normalized()
  errors.append((target-pos).length)
 print(clip,'max right grip marker deviation cm',max(errors))
 assert max(errors)<.2
for clip,stance in [('Walk',15),('Run',6)]:
 for side,offset in [('l',0),('r',acts[clip][2]//2)]:
  heel=[]
  for f in range(1+offset,2+stance+offset):
   pose(clip,f)
   heel.append(rig.pose.bones['foot_'+side].head.y)
  print(clip,side,'stance displacement cm',heel[-1]-heel[0])
  assert all(b>a for a,b in zip(heel,heel[1:]))
assert report[0]['Run']['max_body_ground_distance_cm']>1
print('Grip and gait checks passed')
