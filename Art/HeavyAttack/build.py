import bpy,math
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
sc.render.fps=60;sc.frame_start=1;sc.frame_end=148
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
  for j,deg in enumerate([55,72,48] if side=='_r' else [50,70,46]):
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

game=json.loads((out.parent/'Block/idle_game.json').read_text())
for b in P:
 n=b.name
 if n.endswith('_r') and n.startswith(('thumb','index','middle','pinky','ring')):
  par=b.parent.name
  m=(trans(game[par])@ref[par].inverted()@R[par]).inverted()@trans(game[n])@ref[n].inverted()@R[n]
  b.matrix_basis=R[n].inverted()@R[par]@m
  b.location=V((0,0,0))
  if n in fingers:b.rotation_quaternion=fingers[n].slerp(b.rotation_quaternion,.6)
  fingers[n]=b.rotation_quaternion.copy()
rig.animation_data_clear()
grip=handframe('_r').transposed().to_4x4()@M.Translation(-B['hand_r'])@ref['hand_r']@trans(source['socket'])
def oldBasis(angle,lx,ly):
 rad,roll,yaw=map(math.radians,(angle,lx,ly))
 forward=V((-sin(yaw),-cos(yaw),0));up=V((-cos(yaw)*sin(roll),sin(yaw)*sin(roll),cos(roll)))
 return axes(forward*cos(rad)+up*sin(rad),forward*sin(rad)-up*cos(rad))@M.Rotation(.61,3,'Z')@M.Rotation(.14,3,'X')
# 60 fps. Guard position in centimetres, blade yaw/elevation, torso twist,
# right and left grip controls, and elbow guide. Endpoints share exact poses.
idle_key=(10.6,46,156,-4,36,0,51,-29,-7,88,-8,0)
high=(12.5,40.5,191.5,6,104,-12,112,23,6,46,22,1.34)
raise_keys=[
 (0,*idle_key),
 (4,12,44,154,-6,32,-1,48,-27,-7,90,-6,0),
 (9,17,44,160,-3,44,-6,63,-15,-4,86,6,.05),
 (15,19,46,176,6,66,-10,86,7,2,63,18,.36),
 (20,14,43,189,5,94,-12,107,20,6,48,21,1.22),
 (24,*high)]
strike_keys=[
 (0,*high),
 (3,13,42,193,2,109,-11,115,22,6,46,23,1.34),
 (6,12,52,190,20,90,-7,105,19,6,55,23,1),
 (9,9,61,177,28,61,-2,86,14,4,76,25,.66),
 (11,5.5,66,163,17,29,3,56,11,0,92,19,.47),
 (13,0,65,151,-7,-5,7,23,10,-4,109,6,.30),
 (16,-7,61,142,-25,-30,11,-4,9,-9,127,-9,.07),
 (19,-11,57,139,-33,-37,12,-10,9,-12,139,-14,0),
 (22,-11,55,140,-34,-33,12,-8,7,-12,141,-13,0),
 (27,-6,50,144,-32,-17,9,4,1,-11,135,-9,0),
 (32,2,47,149,-17,8,4,25,-12,-9,108,-6,0),
 (37,10,46,155,-5,34,.3,49,-28,-7,89,-8,0),
 (39,*idle_key)]
def sample(t,keys):
 i=next(i for i in range(len(keys)-1) if t<=keys[i+1][0])
 a,b,c,d=[np.array(keys[j],float) for j in (max(i-1,0),i,i+1,min(i+2,len(keys)-1))]
 dt=c[0]-b[0];u=(t-b[0])/dt
 v0=(c-a)*dt/(c[0]-a[0]) if i else b*0
 v1=(d-b)*dt/(d[0]-b[0]) if i+2<len(keys) else b*0
 return (b+(c-b)*u*u*(3-2*u)+v0*u*(1-u)**2-v1*u*u*(1-u))[1:]
def frame(f):
 if f<=25:return sample(f-1,raise_keys)
 if f>=109:return sample(f-109,strike_keys)
 # Periodic breathing and a smaller settling motion close the loop.
 phase=(f-25)*2*pi/84
 s=sin(phase)*(1-cos(phase))*.77;r=sin(2*phase)*(.5-.5*cos(phase))
 return np.array(high)+np.array([.18*r,.34*s,.42*s,.42*r,.95*s,-.18*s,.55*s,.30*r,0,.4*r,.3*s,0])
samples=[]
last={}
steps={}
def measure(frame):
 for n in ('hand_l','lowerarm_l','upperarm_l','lowerarm_r','hand_r','upperarm_r'):
  q=P[n].rotation_quaternion.copy()
  if n in last:
   deg=math.degrees(2*math.acos(min(1,abs(last[n].dot(q)))))
   steps.setdefault(n,[]).append((round(deg,2),frame))
  last[n]=q
spec=[('Raise',1,25),('Hold',25,109),('Release',109,148)]
for f in range(1,149):
  sc.frame_set(f)
  x,y,z,az,el,tw,angle,lx,ly,spin,tilt,guide=frame(f)
  for n,k in [('spine_03',.45),('spine_04',.55)]:
   setq(n,R[P[n].parent.name].to_quaternion().inverted()@Q((0,0,1),math.radians(tw*k))@R[n].to_quaternion());key(n,f)
  bpy.context.view_layer.update()
  world('neck_01',R['neck_01'].to_quaternion());key('neck_01',f)
  az,el=map(math.radians,(az,el))
  shaft=V((-sin(az)*cos(el),-cos(az)*cos(el),sin(el)))
  center=V((-x,-y,z))
  prior=oldBasis(angle,lx,ly)
  q=prior@grip.to_3x3()
  change=(q@unit((-1,0,-.12))).rotation_difference(shaft).to_matrix()
  roll=sample(f,[(1,0),(10,4),(20,13),(25,13),(109,13),(116,25),(121,32),(128,18),(136,14),(148,0)])[0]
  right=Q(shaft,math.radians(roll)).to_matrix()@change@prior
  old=prior@M.Rotation(-.14,3,'X')@M.Rotation(-.61,3,'Z')
  left=change@old@M.Rotation(-math.radians(spin),3,'Z')@M.Rotation(math.radians(tilt*.85),3,'X')
  left=left.col[2].rotation_difference(shaft).to_matrix()@left
  if f in (1,25,109,115,118,120,121,122,125,128,134,141,148):print('grip',f,round(math.degrees(left.col[1].angle(right.col[1]))))
  for side,sign in [('_r',-1),('_l',1)]:
   basis=right if sign<0 else left
   goal=center-right@(grip@V((17,0,2.7))) if sign<0 else center-shaft*17.3-left@V((3.1,7.45,0))
   cl,U,L,H=[n+side for n in ('clavicle','upperarm','lowerarm','hand')]
   raiseby=max(0,(goal.z-151)/40)
   move(cl,P[cl].head+V((sign*16,-9-raiseby*5,-2+raiseby*8)))
   A=P[U].head.copy();D=goal-A
   a=(B[U]-B[L]).length;b=(B[L]-B[H]).length
   length=min(D.length,a+b-.35);dir=D.normalized()
   if D.length>length+.05:raise ValueError("limit",f,side,round(D.length-length,2))
   pole=V((sign*(1.15+raiseby),.1,-.72+raiseby*.5))
   if sign==1:pole=V((1.45,.1,-.38+guide))
   if sign<0:pole-=basis.col[1]*.82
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
   bend=math.degrees((P['middle_01'+side].head-P[H].head).angle(P[H].head-P[L].head))
   if bend>65:print('bend',f,side,round(bend))
  for n,src in [('ik_hand_gun','hand_r'),('ik_hand_r','hand_r'),('ik_hand_l','hand_l')]:
   P[n].matrix=P[src].matrix@R[src].inverted()@R[n]
   bpy.context.view_layer.update();key(n,f);P[n].keyframe_insert('location',frame=f,group=n)
  for n,q in fingers.items():
   P[n].rotation_quaternion=q;key(n,f)
  measure(f)
  samples.append({n:list(P[n].head) for n in ('hand_r','hand_l','lowerarm_r','lowerarm_l','head','pelvis')})
for fc in rig.animation_data.action.fcurves:
 for kp in fc.keyframe_points:kp.interpolation='LINEAR'
rig.animation_data.action.name='FP_HeavyAttack'
for n,lst in steps.items():print(n,sorted(lst,reverse=True)[:3])
sc.frame_end=148
sc.frame_set(1)

bpy.ops.object.select_all(action='DESELECT')
rig.select_set(True);bpy.context.view_layer.objects.active=rig
assert len(samples)==148
for a,b in [(24,108),(0,147)]:
 for n,v in samples[a].items():assert (V(v)-V(samples[b][n])).length<.01,(a,b,n)
for part,start,end in spec:
 name='A_FP_Heavy_'+part
 sc.frame_start=start;sc.frame_end=end;sc.frame_set(start)
 (out/(name+'.json')).write_text(json.dumps(samples[start-1:end]))
 bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')),use_selection=True,object_types={'ARMATURE'},add_leaf_bones=False,bake_anim=True,bake_anim_use_all_actions=False,bake_anim_use_nla_strips=False,bake_anim_simplify_factor=0,bake_anim_step=1,use_armature_deform_only=False,axis_forward='-Y',axis_up='Z')
sc.frame_start=1;sc.frame_end=148;sc.frame_set(1)
for f,label in [(1,'Raise'),(25,'Hold'),(109,'Release'),(121,'Strike'),(148,'Idle')]:sc.timeline_markers.new(label,frame=f)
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
bpy.ops.object.camera_add(location=(0,-12,168))
cam=sc.camera=bpy.context.object;cam.rotation_euler=(math.pi/2,0,math.pi);cam.data.angle=math.pi/2;cam.data.clip_start=1
sc.render.engine='BLENDER_WORKBENCH'
sh=sc.display.shading;sh.light='STUDIO';sh.color_type='MATERIAL';sh.show_cavity=True;sh.cavity_type='WORLD';sh.show_specular_highlight=True
sc.display.render_aa='8';sc.render.resolution_x=704;sc.render.resolution_y=396;sc.render.resolution_percentage=100
sc.view_settings.view_transform='Standard'


for f in range(1,149):
 sc.frame_set(f)
 cam.location=P['head'].head+V((0,-10,0));cam.keyframe_insert('location',frame=f)
sc.render.resolution_x=1280;sc.render.resolution_y=720
bpy.context.preferences.filepaths.save_version=0
sc.frame_set(25)
bpy.ops.wm.save_as_mainfile(filepath=str(out/'HeavyAttack.blend'))
sc.render.resolution_percentage=50
for f in [1,10,16,25,112,115,118,120,121,122,125,128,136,141,148]:
 sc.frame_set(f);sc.render.filepath=str(out/(str(f)+'.png'));bpy.ops.render.render(write_still=True)


