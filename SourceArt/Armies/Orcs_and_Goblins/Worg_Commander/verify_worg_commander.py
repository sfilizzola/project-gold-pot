"""Blender background verification for the paired Worg Commander. Writes JSON only."""
import os,bpy,bmesh,json
from mathutils import Vector as V
from pathlib import Path
S=bpy.context.scene
mount=bpy.data.objects['Worg'];rider=bpy.data.objects['Commander']
assert rider.parent==mount and rider.parent_bone=='seat'
collections=[bpy.data.collections['LOD'+str(i)] for i in range(4)]
models=[tuple(bpy.data.objects[g+'_LOD'+str(i)] for g in ['SK_Worg','SK_Commander','Battlehammer']) for i in range(4)]
lengths={m.name:int(bpy.data.actions['A_Commander_'+m.name].frame_end)-1 for m in S.timeline_markers}
assert len(lengths)==7
def show(i):
 for j,c in enumerate(collections):c.hide_viewport=c.hide_render=j!=i
 bpy.context.view_layer.update()
def checkseat():
 point=rider.matrix_world@rider.pose.bones['pelvis'].head
 assert (point-mount.pose.bones['seat'].tail).length<.01
 h=rider.pose.bones['hand_l'];p=rider.matrix_world@(h.head.lerp(h.tail,.55))
 assert (p-mount.pose.bones['grip'].head).length<.01
for f in range(1,S.frame_end+1):
 S.frame_set(f);checkseat()
for obj in [mount,rider]:
 for track in obj.animation_data.nla_tracks:track.mute=True
def pose(n,f):
 for obj in [mount,rider]:
  an=obj.animation_data;ac=bpy.data.actions['A_'+obj.name+'_'+n]
  assert ac.frame_end==lengths[n]+1
  an.action=ac;an.action_slot=ac.slots[0]
 S.frame_set(f);checkseat()
from mathutils.bvhtree import BVHTree
from collections import Counter
import json
report={}
for i,objs in enumerate(models):
 show(i)
 report[i]=di={}
 for o in objs:
  assert len(o.data.materials)==1 and o.data.materials[0]==models[0][0].data.materials[0]
  assert o.data.color_attributes.get('Color')
  bm=bmesh.new();bm.from_mesh(o.data)
  assert all(e.is_manifold and e.is_contiguous for e in bm.edges);bm.free()
  assert all(abs(sum(g.weight for g in v.groups)-1)<1e-5 for v in o.data.vertices)
  me=o.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
  assert all(len(f.vertices)==3 for f in me.polygons)
  di[o.name]=[len(me.polygons),min(f.area for f in me.polygons),max(len(v.groups) for v in o.data.vertices)]
 dg=bpy.context.evaluated_depsgraph_get()
 geom=[]
 for o in objs:
  groups=[o.vertex_groups[max(v.groups,key=lambda x:x.weight).group].name for v in o.data.vertices]
  fs=[tuple(p.vertices) for p in o.evaluated_get(dg).data.polygons if o!=objs[1] or groups[p.vertices[0]]!='hand_r']
  geom.append((fs,groups))
 for n,num in lengths.items():
  hits=Counter();low=999;gap=0;diff=0;error=0;bad=[]
  hands={k:[tuple(p.vertices) for p in objs[1].evaluated_get(dg).data.polygons if geom[1][1][p.vertices[0]]==k] for k in ['hand_r','hand_l']}
  for f in range(1,num+2):
   pose(n,f);dg=bpy.context.evaluated_depsgraph_get()
   pts=[[o.matrix_world@v.co for v in o.evaluated_get(dg).data.vertices] for o in objs]
   floor=min(p.z for row in pts for p in row);low=min(low,floor);gap=max(gap,abs(floor))
   if floor<-.05 or (floor>.05 and n!='Run'):bad.append(f)
   if f==1:first=pts
   if f==num+1:diff=max((p-q).length for row,old in zip(pts,first) for p,q in zip(row,old))
   h=rider.pose.bones['hand_l'];p=rider.matrix_world@(h.head.lerp(h.tail,.55))
   error=max(error,(p-mount.pose.bones['grip'].head).length)
   bv=[BVHTree.FromPolygons(row,fs,all_triangles=True) for row,(fs,g) in zip(pts,geom)]
   for j,side in [(2,'hand_r'),(0,'hand_l')]:
    hand=BVHTree.FromPolygons(pts[1],hands[side],all_triangles=True)
    assert hand.overlap(bv[j]), (i,n,f,side)
   for j in [0,1]:
    fs,groups=geom[j];contact=set(groups[fs[y][0]] for x,y in bv[2].overlap(bv[j]))
    if contact and i==0:print('contact',n,f,contact)
    hits.update(contact)
  di[n]=[dict(hits),round(low,3),round(gap,3),round(diff,4),round(error,4),bad]
  print(i,n,di[n])
show(0);pose('Idle',1)
for i,di in report.items():
 for n in lengths:
  h,low,gap,loop,err,bad=di[n]
  assert not h and not bad and err<.01 and (n not in ['Idle','Guard','Walk','Run'] or loop<.01),(i,n,di[n])
 for o in models[i]:
  assert di[o.name][1]>1e-6 and di[o.name][2]<=2,(i,o.name,di[o.name])
 for key in list(di):
  if key in lengths:
   di[key]=dict(zip(['contacts','lowest_z_cm','max_ground_distance_cm','endpoint_difference_cm','rein_marker_error_cm','ground_errors'],di[key]))
  else:
   di[key]=dict(zip(['triangles','min_area_cm2','max_influences'],di[key]))
Path(bpy.data.filepath).with_suffix('.checks.json').write_text(json.dumps(report,indent=2))
print('Passed all paired actions, mesh and preview checks')
