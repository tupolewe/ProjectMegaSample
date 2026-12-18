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
game=json.loads((cache/'pie1_CharacterMesh0.json').read_text())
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
 move(cl,P[cl].head+V((s*16,-9,2)))
 P[cl].rotation_quaternion=cl_start.slerp(P[cl].rotation_quaternion,t)
 bpy.context.view_layer.update()
 A=P[U].head.copy();D=goal-A
 a=(B[U]-B[L]).length;b=(B[L]-B[H]).length
 length=min(D.length,a+b-.45);dir=D.normalized()
 v=unit(pole-dir*pole.dot(dir))
 t=(a*a-b*b+length*length)/(2*length)
 elbow=A+dir*t+v*math.sqrt(max(0,a*a-t*t))
 move(U,elbow);move(L,A+dir*length)
 if side=='_l':
  normal,direction=rotation
  fore=unit(P[H].head-P[L].head)
  basis=axes(normal,direction)
  current=basis.col[1].copy()
  find=fore.rotation_difference(current)
  trim=Q().slerp(find,max(0,1-math.radians(32)/max(.001,find.angle)))
  basis=trim.inverted().to_matrix()@basis
  rotation=(basis@handframe(side).transposed()).to_quaternion()
  if i%2==0:
   grip=goal+basis@V((3,7.5,0))
   def xyz(v):return ','.join(str(round(x,1)) for x in v)
   report.append(f'{i} fore {xyz(fore)} err {round(math.degrees(find.angle))} grip {xyz(grip)} tip {xyz(grip-basis.col[2]*11)}')
 arm=unit(B[H]-B[L])
 local=R[L].to_quaternion().inverted()@arm
 residual=P[L].matrix.to_quaternion().inverted()@rotation@R[L].to_quaternion()
 axisAngle=2*math.atan2(V((residual.x,residual.y,residual.z)).dot(local),residual.w)
 axisAngle=(axisAngle+pi)%(2*pi)-pi
 world(L,P[L].matrix.to_quaternion()@Q(local,axisAngle*.56))
 world(H,rotation@R[H].to_quaternion())
 palm=P['middle_01'+side].head-P[H].head
 assert D.length-length<.05
def put(f,values):
 for name,(loc,q) in values.items():
  b=P[name]
  if b.rotation_quaternion.dot(q)<0:q=-q
  b.location=loc;b.rotation_quaternion=q
  key(name,f)
  b.keyframe_insert('location',frame=f,group=name)
# Times in frames at 60 fps. Wrist position, grip axis, palm direction, elbow pole.
def start(s):
 h='hand'+s
 return gamepose[h].translation,gamepose[h].to_quaternion()@ref[h].to_quaternion().inverted()
l0,ql=start('_l')
r0,qr=start('_r')
left=ql.to_matrix()@handframe('_l')
restkey=(l0,left.col[2],left.col[1],(1,.25,-1))
keys=[
 (0,*restkey),
 (5,(-1,-41,131),(.3,-.25,1),(-.7,-1,-.12),(1,.24,-1)),
 (11,(17,-25,114),(.2,-.68,.7),(-.53,-.8,-.65),(.83,.63,-.52)),
 (15,(21,-14,105),(.22,-.63,.69),(-.38,-.55,-.68),(.68,.76,-.38)),
 (18,(20,-15,105.5),(.22,-.63,.69),(-.38,-.55,-.68),(.68,.76,-.38)),
 (23,(16,-30,127),(.47,-.38,.9),(-.53,-1,.1),(1,.58,-1)),
 (29,(10,-45,148),(.6,-.52,.62),(-.67,-.57,.52),(1,.13,-1)),
 (32,(8,-48,150),(.5,-.74,.5),(-.81,-.4,.51),(1,.1,-1)),
 (34,(4.5,-45,148.5),(.4,-.79,.5),(-.82,-.26,.55),(1,.08,-1)),
 (38,(.6,-32.6,140.8),(.35,-.84,.46),(-.89,-.27,.45),(1,-.31,-1)),
 (40,(.6,-33.8,141.5),(.35,-.84,.46),(-.89,-.27,.45),(1,-.31,-1)),
 (46,(.8,-33.1,141.1),(.34,-.84,.46),(-.89,-.27,.45),(1,-.31,-1)),
 (50,(1.2,-35,141.6),(.35,-.84,.46),(-.89,-.27,.45),(1,-.28,-1)),
 (55,(3,-43,146),(.25,-.65,.69),(-.78,-.44,.55),(.8,-.13,-1)),
 (57,(4,-45,146),(.11,-.48,.86),(-.6,-.68,.48),(.6,-.06,-1)),
 (61,(16,-45,150),(-.15,-.28,1),(-.09,-.95,.51),(.2,.05,-1)),
 (64,(26,-44,148),(-.54,-.05,.82),(.38,-.9,.46),(-.07,.1,-1)),
 (68,(20,-40,138),(-.44,.15,.87),(.17,-1,.22),(.25,.1,-1)),
 (74,(-4,-42,135),(.18,.08,.92),(-.46,-1,.08),(1,.25,-1)),
 (78,*restkey)]
def curve(points,t):
 for j in range(len(points)-1):
  a,b=points[j:j+2]
  if t<=b[0]:
   h=b[0]-a[0];u=(t-a[0])/h
   p=points[max(0,j-1)];n=points[min(len(points)-1,j+2)]
   def val(k):
    x,y=V(a[k]),V(b[k])
    m=(y-V(p[k]))*(h/(b[0]-p[0])) if j else V()
    z=(V(n[k])-x)*(h/(n[0]-a[0])) if j<len(points)-2 else V()
    return x.lerp(y,u*u*(3-2*u))+m*(u*(1-u)**2)-z*(u*u*(1-u))
   return [val(k) for k in range(1,len(a))]
def ease(a,b):
 u=max(0,min(1,(i-a)/(b-a)))
 return u*u*(3-2*u)
report=[]
poses=[]
for i in range(79):
 pose_idle()
 wl,z,y,pole=curve(keys,i)
 t=ease(0,12)*ease(78,68)
 solve('_l',wl,(z,y),pole,t)
 lift=ease(1,21)*ease(77,59)
 kick=ease(33,39)*ease(50,39)
 wr=r0+V((-5,-1.7,7.8))*lift+V((-.7,1,-1.3))*kick
 turn=Q((0,0,1),-.13*lift)@Q((1,0,0),-.27*lift+.04*kick)
 solve('_r',wr,turn@qr,V((-.74,.12,-1)),lift)
 for n,q in fingers.items():
  initial=rest[n][1]
  if n.endswith('_l'):
   shift={'pinky':-.7,'ring':-.35,'middle':0,'index':.35,'thumb':.6}[n.split('_')[0]]
   closed=ease(13+shift,17+shift)*ease(62+shift,58.8+shift)
   loose=.055+.20*ease(64,73)
   grip=Q().slerp(q,loose+(1-loose)*closed)
   if n.startswith('thumb'):
    grip=Q(R[n].to_quaternion().inverted()@handframe('_l').col[0],math.radians(-12)*closed)@grip
   if not n.startswith('thumb') and '_01_' in n:
    spread={'pinky':-13,'ring':-6,'middle':1,'index':10}[n.split('_')[0]]
    grip=Q(R[n].to_quaternion().inverted()@handframe('_l').col[0],math.radians(spread)*ease(59,63)*ease(72,65))@grip
   P[n].rotation_quaternion=initial.slerp(grip,ease(1,8)*ease(77,68))
  elif n.startswith('index'):
   P[n].rotation_quaternion=initial.slerp(Q(),lift*.84)
 for n,src in [('ik_hand_gun','hand_r'),('ik_hand_r','hand_r'),('ik_hand_l','hand_l')]:
  P[n].matrix=P[src].matrix@R[src].inverted()@R[n]
  bpy.context.view_layer.update()
 poses.append(take())
 if i in (0,32,38,64):
  basis=handframe('_l').transposed()@R['hand_l'].to_3x3()@P['hand_l'].matrix.to_3x3().inverted()
  for name in ('thumb_01_l','thumb_03_l','index_01_l','index_03_l','pinky_03_l'):
   report.append(str(i)+' '+name+' '+str(basis@(P[name].head-P['hand_l'].head))+' '+str(basis@(P[name].tail-P['hand_l'].head)))
for n in ('upperarm_l','upperarm_r','lowerarm_l','lowerarm_r','hand_l','hand_r'):
 d=[]
 for k in range(1,len(poses)):
  angle=math.degrees(poses[k-1][n][1].rotation_difference(poses[k][n][1]).angle)
  d.append((round(min(angle,360-angle),1),k))
 report.append(n+' '+str(sorted(d,reverse=True)[:5]))
(out/'track.txt').write_text('\n'.join(report))
for f,pose in enumerate(poses,1):put(f,pose)
for fc in rig.animation_data.action.fcurves:
 for kp in fc.keyframe_points:kp.interpolation='LINEAR'
rig.animation_data.action.name='FP_Heal'
bpy.ops.object.select_all(action='DESELECT');rig.select_set(True);bpy.context.view_layer.objects.active=rig

sc.frame_start=1;sc.frame_end=79;sc.frame_set(1)
samples=[]
for f in range(1,80):
 sc.frame_set(f)
 samples.append({n:list(P[n].head) for n in ('hand_r','hand_l','lowerarm_r','lowerarm_l','head','pelvis','index_03_l','index_03_r')})
bpy.ops.export_scene.fbx(filepath=str(out/'A_FP_Heal.fbx'),use_selection=True,object_types={'ARMATURE'},add_leaf_bones=False,bake_anim=True,bake_anim_use_all_actions=False,bake_anim_use_nla_strips=False,bake_anim_simplify_factor=0,bake_anim_step=1,use_armature_deform_only=False,axis_forward='-Y',axis_up='Z')
(out/'poses.json').write_text(json.dumps({'Heal':samples}))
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
sc.world=bpy.data.worlds.new('Studio');sc.world.color=(.045,.06,.085)
bpy.ops.object.camera_add(location=(-5.146,-15.474,155.866))
cam=sc.camera=bpy.context.object;cam.rotation_euler=(math.pi/2,0,math.pi);cam.data.angle=math.pi/2;cam.data.clip_start=1
sc.render.engine='BLENDER_WORKBENCH'
sh=sc.display.shading;sh.light='STUDIO';sh.color_type='MATERIAL';sh.show_cavity=True;sh.cavity_type='WORLD';sh.show_specular_highlight=True
sc.display.render_aa='8';sc.render.resolution_x=704;sc.render.resolution_y=396;sc.render.resolution_percentage=100
sc.view_settings.view_transform='Standard'


for f,n in [(1,'Idle'),(17,'Grip'),(33,'Draw'),(39,'Press'),(51,'Withdraw'),(62,'Release'),(79,'Idle')]:sc.timeline_markers.new(n,frame=f)
sc.render.resolution_x=1280;sc.render.resolution_y=720;sc.frame_set(33)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Heal.blend'))
sc.render.resolution_percentage=42
for f in [1,26,30,33,37,39,56,62,64,69,75]:
 sc.frame_set(f);sc.render.filepath=str(out/(str(f)+'.png'));bpy.ops.render.render(write_still=True)
