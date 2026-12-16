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
sc.render.fps=60;sc.frame_start=1;sc.frame_end=111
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
def angles(v):return [round(math.degrees(math.atan2(-v.x,-v.y))),round(math.degrees(math.asin(unit(v).z)))]

# Maintain the source timing and torso curves. Controls are guard XYZ (cm),
# azimuth and elevation, in the character's local space.
tracks=[[
 (1,17,45,158,51,0,-29,-7,0),
 (5,20,43,162,63,-3,-12,-4,0),
 (10,24,36,173,88,-9,24,4,0),
 (14,24,32,180,111,-14,44,7,0),
 (16,23,34,181,110,-13,47,7,0),
 (19,17,44,174,88,-7,50,5,0),
 (22,4,49,158,46,3,51,0,0),
 (24,-6,49,155,15,10,52,-13,0),
 (27,-17,43,148,-9,16,54,-27,0),
 (30,-21,39,145,-15,18,53,-34,0),
 (33,-19,38,143,-14,16,43,-31,0),
 (37,-4,40,141,7,8,7,-23,0),
 (41,14,45,155,44,1,-26,-10,0),
 (43,17,45,158,51,0,-29,-7,0)]
,[
 (1,-21,39,145,-15,18,53,-34,0),
 (4,-22,38,145,-22,19,69,-37,0),
 (8,-23,40,150,-19,20,97,-29,0),
 (11,-19,44,154,-18,16,103,-26,0),
 (14,-10,49,155,-8,8,103,-25,0),
 (16,0,52,155,0,0,95,-16,0),
 (18,11,49,155,18,-8,89,-10,0),
 (21,22,44,154,44,-16,88,3,0),
 (24,25,40,150,54,-19,89,9,0),
 (28,23,39,149,50,-17,86,8,0)]
,[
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
]
controls=[
[(1,10.6,46,156,-4,36),(5,16,45,158,-5,42),(10,22,41,169,13,53),(14,24,39,176,40,59),(16,24,40,176,43,58),(19,19,49,171,31,42),(22,6,54,162,4,19),(24,-6,54,155,-19,4),(27,-16,48,149,-46,-6),(30,-20,44,147,-57,-6),(33,-19,44,146,-57,-5),(37,-6,46,144,-35,7),(41,10,46,152,-10,33),(43,10.6,46,156,-4,36)],
[(1,-20,44,147,-57,-6),(4,-22,43,147,-64,-1),(8,-23,45,148,-69,5),(11,-21,48,149,-65,8),(14,-12,53,150,-51,9),(16,-2,56,150,-34,9),(18,10,54,150,-12,9),(21,21,48,150,20,9),(24,25,44,149,35,10),(28,24,43,147,31,9)],
[(1,24,43,147,31,9),(5,23,41,145,27,6),(8,22,44,144,24,-6),(11,19,50,146,11,-16),(14,10,55,152,10,-8),(16,0,55,158,-10,7),(19,-14,49,168,-34,14),(22,-19,46,173,-59,17),(25,-18,45,174,-65,18),(29,-12,43,171,-54,16),(34,4,46,159,-24,24),(38,10,46,156,-6,36),(40,10.6,46,156,-4,36)]]
def interp(f,rows):
 i=next(i for i,r in enumerate(rows[:-1]) if f<=rows[i+1][0])
 a,b,c,d=[V(rows[j]) for j in [max(i-1,0),i,i+1,min(i+2,len(rows)-1)]]
 dt=c[0]-b[0];t=(f-b[0])/dt
 v0=(c-a)*dt/(c[0]-a[0]) if i else b*0
 v1=(d-b)*dt/(d[0]-b[0]) if i+2<len(rows) else b*0
 return b+(c-b)*t*t*(3-2*t)+v0*t*(1-t)**2-v1*t*t*(1-t)
def tune(f):
 keys=np.array([[1,88,-8,0],[7,96,12,0],[10,76,23,2],[13,43,24,5],[16,34,25,6],[19,55,31,5],[22,123,30,2],[25,157,0,0],[30,151,-17,0],[34,133,-15,0],[38,103,-5,0],[43,88,-8,0]])
 w=np.exp(-((f-keys[:,0])/2.3)**2)
 return (w@keys[:,1:])/w.sum()

samples=[]
last={}
steps={}
def measure(frame):
 for n in ('hand_l','lowerarm_l','upperarm_l','lowerarm_r','hand_r','upperarm_r'):
  q=P[n].rotation_quaternion.copy()
  if n in last and frame!=44:
   deg=math.degrees(2*math.acos(min(1,abs(last[n].dot(q)))))
   steps.setdefault(n,[]).append((round(deg,2),frame))
  last[n]=q

spec=[('SlashRL_v2','A_FP_Slash_RL_v2',43),('Combo02','A_FP_Combo02_LR',28),('Combo03','A_FP_Combo03_RL_Up',40)]
for idx,(folder,asset,count) in enumerate(spec):
 for i in range(1,count+1):
  f=[0,43,71][idx]+i
  sc.frame_set(f)
  _,_,_,_,angle,tw,lx,ly,_=interp(i,tracks[idx])
  _,x,y,z,az,el=interp(i,controls[idx])
  if idx==0:spin,tilt,_=tune(i)
  if idx==1:spin,tilt=[np.interp(i,[1,5,10,14,18,22,28],v) for v in ([tune(30)[0],185,207,218,216,211,200],[tune(30)[1],-30,-35,-16,19,32,31])]
  if idx==2:spin,tilt=[np.interp(i,[1,5,8,11,14,16,19,23,28,34,40],v) for v in ([200,179,153,129,116,100,85,78,79,83,tune(1)[0]],[31,31,26,20,16,8,-5,-10,-14,-10,tune(1)[1]])]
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
  right=change@prior
  old=prior@M.Rotation(-.14,3,'X')@M.Rotation(-.61,3,'Z')
  left=change@old@M.Rotation(-math.radians(spin),3,'Z')@M.Rotation(math.radians(tilt*.85),3,'X')
  left=left.col[2].rotation_difference(shaft).to_matrix()@left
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
   if sign==1:pole=V((1.45,.1,-.38+.53*math.exp(-(([i,i+29,i+56][idx]-21)/3.2)**2)))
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
   if bend>70:print('bend',f,side,round(bend))
  for n,src in [('ik_hand_gun','hand_r'),('ik_hand_r','hand_r'),('ik_hand_l','hand_l')]:
   P[n].matrix=P[src].matrix@R[src].inverted()@R[n]
   bpy.context.view_layer.update();key(n,f);P[n].keyframe_insert('location',frame=f,group=n)
  for n,q in fingers.items():
   P[n].rotation_quaternion=q;key(n,f)
  measure(f)
  samples.append({n:list(P[n].head) for n in ('hand_r','hand_l','lowerarm_r','lowerarm_l','head','pelvis')})
for fc in rig.animation_data.action.fcurves:
 for kp in fc.keyframe_points:kp.interpolation='LINEAR'
rig.animation_data.action.name='FP_Combo'
for n,lst in steps.items():print(n,sorted(lst,reverse=True)[:3])
sc.frame_end=111
sc.frame_set(1)

bpy.ops.object.select_all(action='DESELECT')
rig.select_set(True);bpy.context.view_layer.objects.active=rig
assert len(samples)==111
for a,b in [(29,43),(70,71),(0,110)]:
 for n,v in samples[a].items():assert (V(v)-V(samples[b][n])).length<.01,(a,b,n)
for start,(folder,name,count) in zip([1,44,72],spec):
 sc.frame_start=start;sc.frame_end=start+count-1;sc.frame_set(start)
 (out/(name+'.json')).write_text(json.dumps(samples[start-1:start-1+count]))
 bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')),use_selection=True,object_types={'ARMATURE'},add_leaf_bones=False,bake_anim=True,bake_anim_use_all_actions=False,bake_anim_use_nla_strips=False,bake_anim_simplify_factor=0,bake_anim_step=1,use_armature_deform_only=False,axis_forward='-Y',axis_up='Z')
sc.frame_start=1;sc.frame_end=111;sc.frame_set(1)
for f,label in [(1,'01'),(30,'01 > 02'),(44,'02'),(72,'03'),(111,'Idle')]:sc.timeline_markers.new(label,frame=f)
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


for f in range(1,112):
 sc.frame_set(f)
 cam.location=P['head'].head+V((0,-10,0));cam.keyframe_insert('location',frame=f)
sc.render.resolution_x=960;sc.render.resolution_y=540
bpy.context.preferences.filepaths.save_version=0
sc.frame_set(21)
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Combo.blend'))
sc.render.resolution_percentage=50
for f in [1,10,15,19,21,23,25,30,55,59,62,70,83,87,95,101,110]:
 sc.frame_set(f);sc.render.filepath=str(out/(str(f)+'.png'));bpy.ops.render.render(write_still=True)
