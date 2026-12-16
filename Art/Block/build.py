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
game=json.loads((out/'idle_game.json').read_text())
gamepose={n:trans(v) for n,v in game.items() if n in ref}
for n in gamepose:
 if n.startswith(('thumb','index','ring','middle','pinky')):
  h='hand'+n[-2:]
  idle[n]=idle[h]@gamepose[h].inverted()@gamepose[n]
link=R['hand_r'].inverted()@ref['hand_r']@trans(source['socket'])
def handframe(side):
 return axes(B['index_01'+side]-B['pinky_01'+side],B['middle_01'+side]-B['hand'+side])
for side in ('_r','_l'):
 for a,b in [('clavicle','upperarm'),('upperarm','lowerarm'),('lowerarm','hand')]:children[a+side]=b+side
 for digit in ['index','middle','ring','pinky']:
  for j,deg in enumerate([48,70,44] if side=='_r' else [43,63,41]):
   n=digit+'_0'+str(j+1)+side
   axis=R[n].to_quaternion().inverted()@handframe(side).col[2]
   P[n].rotation_quaternion=Q(axis,math.radians(deg*(1 if side=='_r' else -1)))
   key(n,1)
 for idx,deg in [('01',-22),('02',-19),('03',-14)]:
  n='thumb_'+idx+side
  axis=R[n].to_quaternion().inverted()@handframe(side).col[1]
  P[n].rotation_quaternion=Q(axis,math.radians(deg*(1 if side=='_r' else -.63)));key(n,1)

fingers={b.name:b.rotation_quaternion.copy() for b in P if b.name.startswith(('thumb','ring','index','pinky','middle')) and not 'metacarpal' in b.name}
rig.animation_data_clear()
def pose_idle():
 for b in P:
  n=b.name
  if n not in idle:continue
  mat=idle[n]@ref[n].inverted()@R[n]
  if b.parent:
   p=b.parent.name
   mat=(idle[p]@ref[p].inverted()@R[p]).inverted()@mat
   mat=R[p]@mat
  b.matrix_basis=R[n].inverted()@mat
 bpy.context.view_layer.update()
pose_idle()
def take():
 return {b.name:(b.location.copy(),b.rotation_quaternion.copy()) for b in P}
rest=take()
print('idle',P['hand_r'].head,P['hand_l'].head)
def solve(side,goal,rotation,pole,t=1):
 cl,U,L,H=[n+side for n in ('clavicle','upperarm','lowerarm','hand')]
 s=1 if side=='_l' else -1
 cl_start=P[cl].rotation_quaternion.copy()
 a0=gamepose[U].translation;b0=gamepose[L].translation
 d0=unit(gamepose[H].translation-a0)
 via=unit((b0-a0)-d0*d0.dot(b0-a0))
 pole=via.lerp(unit(pole),t)
 move(cl,P[cl].head+V((s*12,-13,4)))
 P[cl].rotation_quaternion=cl_start.slerp(P[cl].rotation_quaternion,t)
 bpy.context.view_layer.update()
 A=P[U].head.copy();D=goal-A
 a=(B[U]-B[L]).length;b=(B[L]-B[H]).length
 length=min(D.length,a+b-.45);dir=D.normalized()
 v=unit(pole-dir*pole.dot(dir))
 t=(a*a-b*b+length*length)/(2*length)
 elbow=A+dir*t+v*math.sqrt(max(0,a*a-t*t))
 move(U,elbow);move(L,A+dir*length)
 arm=unit(B[H]-B[L])
 local=R[L].to_quaternion().inverted()@arm
 residual=P[L].matrix.to_quaternion().inverted()@rotation@R[L].to_quaternion()
 axisAngle=2*math.atan2(V((residual.x,residual.y,residual.z)).dot(local),residual.w)
 axisAngle=(axisAngle+pi)%(2*pi)-pi
 world(L,P[L].matrix.to_quaternion()@Q(local,axisAngle*.56))
 world(H,rotation@R[H].to_quaternion())
 palm=P['middle_01'+side].head-P[H].head
 assert D.length-length<.05
 print('check',side,'reach error',round(D.length-length,2),'bend',round(math.degrees((P[H].head-P[L].head).angle(palm))),'pos',P[H].head,'elbow',P[L].head)
def guard(roll=0,spin=0,phase=0):
 pose_idle()
 for n,q in fingers.items():P[n].rotation_quaternion=q
 axis=unit((-1,-.18,.253+.003*phase))
 zz=unit(V((0,1,0))-axis*axis.y)
 basis=M((axis,zz.cross(axis),zz)).transposed()@M.Rotation(math.radians(roll),3,'X')
 stop=V((-11.65+.09*phase,-39.7+.10*phase,161.5+.16*phase))
 origin=stop-basis@V((17,0,2.7))
 wr=basis@link.to_3x3().inverted()
 goal=origin-wr@link.translation
 solve('_r',goal,wr.to_quaternion()@R['hand_r'].to_quaternion().inverted(),V((-1.1,-.28,-1.05)))
 for n,q in fingers.items():
  P[n].rotation_quaternion=q
 anchor=origin+basis@V((34.3,0,4.9))
 left=axes(-axis,V((0,-1,0)))@M.Rotation(math.radians(spin),3,'Z')@M.Rotation(-.52,3,'X')
 solve('_l',anchor-left@V((3.1,7.75,0)),(left@handframe('_l').transposed()).to_quaternion(),V((-.6,.5,-1)))
 for n,src in [('ik_hand_gun','hand_r'),('ik_hand_r','hand_r'),('ik_hand_l','hand_l')]:
  P[n].matrix=P[src].matrix@R[src].inverted()@R[n]
  bpy.context.view_layer.update()
 return take()

pose_idle()
def hands():
 return [P['hand'+s].matrix.copy() for s in ('_r','_l')]
begin=[gamepose[n]@ref[n].inverted()@R[n] for n in ('hand_r','hand_l')]
guard(90,-53)
finish=hands()
def transition(t):

 if t==1:return poses[0]
 pose_idle()
 def mix(a,b):
  return M.Translation(a.translation.lerp(b.translation,t))@a.to_quaternion().slerp(b.to_quaternion(),t).to_matrix().to_4x4()
 handle=M.Translation((17,0,2.7))
 pivot=mix(begin[0]@link@handle,finish[0]@link@handle)
 pivot.translation+=V((.5,-1.7,.5))*sin(pi*t)
 right=pivot@handle.inverted()@link.inverted()
 left=right@mix(begin[0].inverted()@begin[1],finish[0].inverted()@finish[1])
 for s,m,pole in [('_r',right,(-1.1,-.28,-1.05)),('_l',left,(-.6,.5,-1))]:
  solve(s,m.translation,m.to_quaternion()@R['hand'+s].to_quaternion().inverted(),V(pole),t)
 for n,q in fingers.items():
  P[n].rotation_quaternion=rest[n][1].slerp(q,min(1,t*1.35))
 for n,src in [('ik_hand_gun','hand_r'),('ik_hand_r','hand_r'),('ik_hand_l','hand_l')]:
  P[n].matrix=P[src].matrix@R[src].inverted()@R[n]
  bpy.context.view_layer.update()
 return take()
poses=[guard(90,-53,i) for i in [0,1,-1]]
rig.animation_data_clear()
def blend(a,b,t):
 return {n:(a[n][0].lerp(b[n][0],t),a[n][1].slerp(b[n][1],t)) for n in a}
def put(f,values):
 for name,(loc,q) in values.items():
  b=P[name]
  if b.rotation_quaternion.dot(q)<0:q=-q
  b.location=loc;b.rotation_quaternion=q
  key(name,f)
  b.keyframe_insert('location',frame=f,group=name)
def ease(t):return t*t*(3-2*t)
starts=[transition(ease(i/12)) for i in range(13)]
ends=[transition(ease((15-i)/15)) for i in range(1,16)]
for i in range(13):put(i+1,starts[i])
for i in range(1,97):
 wave=sin(i*2*pi/96)
 put(i+13,blend(poses[0],poses[1 if wave>=0 else 2],abs(wave)))
for i in range(1,16):put(i+109,ends[i-1])
for fc in rig.animation_data.action.fcurves:
 for kp in fc.keyframe_points:kp.interpolation='LINEAR'
rig.animation_data.action.name='FP_Block'
bpy.ops.object.select_all(action='DESELECT');rig.select_set(True);bpy.context.view_layer.objects.active=rig
samples={}
for name,a,b in [('Start',1,13),('Hold',13,109),('End',109,124)]:
 sc.frame_start=a;sc.frame_end=b;sc.frame_set(a)
 samples[name]=[]
 for f in range(a,b+1):
  sc.frame_set(f)
  samples[name].append({n:list(P[n].head) for n in ('hand_r','hand_l','lowerarm_r','lowerarm_l','head','pelvis')})
 bpy.ops.export_scene.fbx(filepath=str(out/('A_FP_Block_'+name+'.fbx')),use_selection=True,object_types={'ARMATURE'},add_leaf_bones=False,bake_anim=True,bake_anim_use_all_actions=False,bake_anim_use_nla_strips=False,bake_anim_simplify_factor=0,bake_anim_step=1,use_armature_deform_only=False,axis_forward='-Y',axis_up='Z')
(out/'poses.json').write_text(json.dumps(samples))
sc.frame_start=1;sc.frame_end=124;sc.frame_set(13)
import bmesh
mesh=next(o for o in sc.objects if o.type=='MESH')
bm=bmesh.new();bm.from_mesh(mesh.data)
bmesh.ops.delete(bm,geom=[v for v in bm.verts if v.co.z>151 and abs(v.co.x)<14],context='VERTS')
bm.to_mesh(mesh.data);bm.free()
mesh.data.materials.clear()
def mat(name,c):
 m=bpy.data.materials.new(name);m.diffuse_color=(*c,1);return m
mesh.data.materials.append(mat('Titanium',(.21,.26,.34)))
for p in mesh.data.polygons:p.material_index=0
original=set(sc.objects)
bpy.ops.import_scene.fbx(filepath=str(cache/'block_prop.fbx'),use_custom_normals=False)
prop=next(o for o in sc.objects if o not in original and o.type=='MESH')
pm=prop.matrix_world.copy()
prop.parent=None;prop.modifiers.clear()
prop.data.transform(pm)
prop.matrix_world=M.Identity(4)
for o in list(sc.objects):
 if o not in original and o!=prop:bpy.data.objects.remove(o,do_unlink=True)

prop.data.materials.clear()
prop.data.materials.append(mat('Blade',(.36,.43,.51)))
prop.data.materials.append(mat('Hilt',(.022,.031,.048)))
prop.data.materials.append(mat('Trim',(.04,.48,.65)))
for p in prop.data.polygons:p.material_index=1 if p.center.x>55 else (2 if p.center.z<.1*p.center.x-2 and abs(p.center.y)>.9 else 0)
prop.parent=rig;prop.parent_type='BONE';prop.parent_bone='hand_r'
bpy.context.view_layer.update()
prop.matrix_world=P['hand_r'].matrix@link@M.Scale(.2,4)
sc.world=bpy.data.worlds.new('Studio');sc.world.color=(.045,.06,.085)
bpy.ops.object.camera_add(location=(-5.146,-15.474,155.866))
cam=sc.camera=bpy.context.object;cam.rotation_euler=(math.pi/2,0,math.pi);cam.data.angle=math.pi/2;cam.data.clip_start=1
sc.render.engine='BLENDER_WORKBENCH'
sh=sc.display.shading;sh.light='STUDIO';sh.color_type='MATERIAL';sh.show_cavity=True;sh.cavity_type='WORLD';sh.show_specular_highlight=True
sc.display.render_aa='8';sc.render.resolution_x=704;sc.render.resolution_y=396;sc.render.resolution_percentage=100
sc.view_settings.view_transform='Standard'

for f,n in [(1,'Start'),(13,'Hold'),(109,'End'),(124,'Idle')]:sc.timeline_markers.new(n,frame=f)
sc.render.resolution_x=1280;sc.render.resolution_y=720
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Block.blend'))
sc.render.resolution_percentage=55
for f in [1,4,7,10,13,116]:
 sc.frame_set(f);sc.render.filepath=str(out/(str(f)+'.png'));bpy.ops.render.render(write_still=True)
