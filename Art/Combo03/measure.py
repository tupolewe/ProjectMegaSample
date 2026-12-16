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
# frame, screen right, depth, height, pitch, torso, roll, yaw, unused
rows=[
 (1,23,39,149,50,-17,86,8,0),
 (5,22,37,144,36,-19,57,31,0),
 (8,21,39,144,6,-18,28,55,0),
 (11,16,45,147,-13,-13,25,48,0),
 (14,7,51,152,2,-5,18,35,0),
 (16,-1,50,157,14,3,7,17,0),
 (19,-12,43,166,42,13,-26,-5,0),
 (22,-17,39,177,76,19,-42,-16,0),
 (25,-16,38,179,86,18,-43,-15,0),
 (29,-9,37,174,79,14,-45,-6,0),
 (34,8,42,161,59,5,-39,-3,0),
 (38,16,45,158,51,1,-30,-7,0),
 (40,17,45,158,51,0,-29,-7,0)]
def interp(f):
 i=next(i for i,r in enumerate(rows[:-1]) if f<=rows[i+1][0])
 a,b,c,d=[V(rows[j]) for j in [max(i-1,0),i,i+1,min(i+2,len(rows)-1)]]
 dt=c[0]-b[0];t=(f-b[0])/dt
 v0=(c-a)*dt/(c[0]-a[0]) if i else b*0
 v1=(d-b)*dt/(d[0]-b[0]) if i+2<len(rows) else b*0
 return b+(c-b)*t*t*(3-2*t)+v0*t*(1-t)**2-v1*t*t*(1-t)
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
import json
samples=[]
import numpy as np
def tune(f):
 keys=np.array([[1,88,-8,0],[7,96,12,0],[10,76,23,2],[13,43,24,5],[16,34,25,6],[19,55,31,5],[22,123,30,2],[25,157,0,0],[30,151,-17,0],[34,133,-15,0],[38,103,-5,0],[43,88,-8,0]])
 w=np.exp(-((f-keys[:,0])/2.3)**2)
 return (w@keys[:,1:])/w.sum()
for f in range(1,41):
 sp,ti,reach=tune(1)
 spin,tilt=[np.interp(f,[1,5,8,11,14,16,19,23,28,34,40],vals) for vals in ([200,179,153,129,116,100,85,78,79,83,sp],[31,31,26,20,16,8,-5,-10,-14,-10,ti])]
 sc.frame_set(f)
 _,x,y,z,angle,tw,lx,ly,lz=interp(f)
 for n,k in [('spine_03',.45),('spine_04',.55)]:
  setq(n,R[P[n].parent.name].to_quaternion().inverted()@Q((0,0,1),math.radians(tw*k))@R[n].to_quaternion());key(n,f)
 bpy.context.view_layer.update()
 world('neck_01',R['neck_01'].to_quaternion());key('neck_01',f)
 rad=math.radians(angle)
 yaw=math.radians(ly);roll=math.radians(lx)
 forward=V((-sin(yaw),-cos(yaw),0));up=V((-cos(yaw)*sin(roll),sin(yaw)*sin(roll),cos(roll)))
 blade=forward*cos(rad)+up*sin(rad)
 along=forward*sin(rad)-up*cos(rad)
 center=V((-x,-y-reach,z))
 for side,sign in [('_r',-1),('_l',1)]:
  anchor=center-blade*(0 if sign<0 else 11.3)
  basis=axes(blade,along)@M.Rotation(-sign*.61,3,'Z')@M.Rotation(.14,3,'X')
  if sign==1:basis=axes(blade,along)@M.Rotation(-math.radians(spin),3,'Z')@M.Rotation(math.radians(tilt*.85),3,'X')
  goal=anchor-basis@V((sign*3.1,7.75,0))
  cl,U,L,H=[n+side for n in ('clavicle','upperarm','lowerarm','hand')]
  raiseby=max(0,(goal.z-151)/40)
  move(cl,P[cl].head+V((sign*16,-9-raiseby*5,-2+raiseby*8)))
  A=P[U].head.copy();D=goal-A
  a=(B[U]-B[L]).length;b=(B[L]-B[H]).length
  length=min(D.length,a+b-.35);dir=D.normalized()
  if D.length>length+.05:print("limit",f,side,round(D.length-length,2))
  pole=V((sign*(1.15+raiseby),.1,-.72+raiseby*.5))

  if sign<0:pole+=V((0,0,0))*math.sin(math.pi*max(0,min(1,(f-4)/28)))**2
  if sign==1:pole=V((1.45,.1,-.38+.53*math.exp(-((f+8)/3.2)**2)))
  v=unit(pole-dir*pole.dot(dir))
  t=(a*a-b*b+length*length)/(2*length)
  elbow=A+dir*t+v*math.sqrt(max(0,a*a-t*t))
  move(U,elbow);move(L,A+dir*length)
  rot=basis@handframe(side).transposed()
  world(H,rot.to_quaternion()@R[H].to_quaternion())
  if sign==1:
   arm=unit(B[H]-B[L])
   # distribute axial rotation over the forearm
   local=R[L].to_quaternion().inverted()@arm
   residual=P[L].matrix.to_quaternion().inverted()@rot.to_quaternion()@R[L].to_quaternion()
   axisAngle=2*math.atan2(V((residual.x,residual.y,residual.z)).dot(local),residual.w)
   axisAngle=(axisAngle+pi)%(2*pi)-pi
   world(L,P[L].matrix.to_quaternion()@Q(local,axisAngle*.56))
   world(H,rot.to_quaternion()@R[H].to_quaternion())
  for n in (cl,U,L,H):key(n,f)
  if sign<0 and f%2==0:
   print(f,side,[round(t,1) for t in (axes(blade,along).transposed()@(P[H].head-P[L].head).normalized())],round(math.degrees((P['middle_01'+side].head-P[H].head).angle(P[H].head-P[L].head))))
  if sign==1:
   palm=P['middle_01_l'].head-P[H].head
   vec=P[H].head-P[L].head
   if f==1: bends=[];rotations=[]
   bends.append(math.degrees(vec.angle(palm)))
   rotations.append([P[n].matrix.to_quaternion() for n in (L,H)])

