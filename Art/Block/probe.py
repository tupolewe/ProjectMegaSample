import bpy,math,random
from pathlib import Path
from mathutils import Vector as V
from math import sin,cos,pi
out=Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
sc.unit_settings.scale_length=.01
bpy.ops.import_scene.fbx(filepath=str(out.parents[1]/'Saved/CodexAnalysis/Manny.fbx'),ignore_leaf_bones=False,automatic_bone_orientation=False,use_custom_normals=False)
rig=next(o for o in sc.objects if o.type=='ARMATURE')
B={b.name:rig.matrix_world @ b.head_local for b in rig.data.bones}
from mathutils import Matrix as M,Quaternion as Q
rig.animation_data_clear()
P=rig.pose.bones
R={b.name:b.matrix_local.copy() for b in rig.data.bones}
sc.render.fps=60;sc.frame_start=1;sc.frame_end=40
def unit(x):return V(x).normalized()
def axes(a,b):
 z=unit(a);x=unit(V(b).cross(z));y=z.cross(x)
 return M([x,y,z]).transposed()
def setq(n,q):
 par=P[n].parent
 local=R[n].to_quaternion()
 if par:local=R[par.name].to_quaternion().inverted() @ local
 P[n].rotation_quaternion=local.inverted() @ q
def world(n,q):
 par=P[n].parent
 setq(n,par.matrix.to_quaternion().inverted() @ q if par else q)
 bpy.context.view_layer.update()
def move(n,pt):
 world(n,(B[children[n]]-B[n]).rotation_difference(pt-P[n].head) @ R[n].to_quaternion())
children={}
def key(n,f):
 pb=P[n];pb.keyframe_insert('rotation_quaternion',frame=f,group=n)
import json,numpy as np
cache=out.parents[1]/'Saved/CodexAnalysis'
source=json.loads((cache/'block_pose.json').read_text())
def trans(t):return M.Translation(t[0])@Q(t[1]).to_matrix().to_4x4()
ref={n:trans(v[0]) for n,v in source.items() if n!='socket'}
idle={n:trans(v[1]) for n,v in source.items() if n!='socket'}
link=R['hand_r'].inverted()@ref['hand_r']@trans(source['socket'])
def handframe(side):
 return axes(B['index_01'+side]-B['pinky_01'+side],B['middle_01'+side]-B['hand'+side])
for side in ('_r','_l'):
 for a,b in [('clavicle','upperarm'),('upperarm','lowerarm'),('lowerarm','hand')]:children[a+side]=b+side
 for digit in ['index','middle','ring','pinky']:
  for j,deg in enumerate([43,63,41] if side=='_r' else [43,63,41]):
   n=digit+'_0'+str(j+1)+side
   axis=R[n].to_quaternion().inverted()@handframe(side).col[2]
   P[n].rotation_quaternion=Q(axis,math.radians(deg*(1 if side=='_r' else -1)))
   key(n,1)
 for idx,deg in [('01',-22),('02',-19),('03',-14)]:
  n='thumb_'+idx+side
  axis=R[n].to_quaternion().inverted()@handframe(side).col[1]
  P[n].rotation_quaternion=Q(axis,math.radians(deg*(1 if side=='_r' else -.63)));key(n,1)
original=set(sc.objects)
bpy.ops.import_scene.fbx(filepath=str(cache/'block_prop.fbx'),use_custom_normals=False)
prop=next(o for o in sc.objects if o not in original and o.type=='MESH')
pm=prop.matrix_world.copy()
prop.parent=None;prop.modifiers.clear()
prop.data.transform(pm)
prop.matrix_world=M.Identity(4)
for o in list(sc.objects):
 if o not in original and o!=prop:bpy.data.objects.remove(o,do_unlink=True)
points=np.array([v.co[:] for v in prop.data.vertices])
print(points.min(0),points.max(0))
for i in range(-240,241,20):
 pts=points[abs(points[:,0]-i)<10]
 if len(pts):print(i,len(pts),np.round((pts[:,1:].min(0)+pts[:,1:].max(0))*.5,1),np.round(np.ptp(pts[:,1:],axis=0),1))
print('palm',handframe('_r').transposed().to_4x4()@M.Translation(-B['hand_r'])@ref['hand_r']@trans(source['socket']))
print('IDLE',idle['hand_r']@trans(source['socket']))
