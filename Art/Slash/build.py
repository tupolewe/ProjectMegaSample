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
sc.render.fps=60;sc.frame_start=1;sc.frame_end=43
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
# frame, right wrist in camera space, pitch, torso, left wrist
rows=[
 (1,28,43,163,66,0,24,32,134),
 (5,28,42,166,76,-2,25,35,135),
 (10,17,35,180,106,-6,26,38,138),
 (14,9,34,192,132,-8,24,39,139),
 (16,9,35,191,126,-7,24,38,138),
 (19,8,44,180,92,-2,26,34,136),
 (22,7,50,161,49,5,28,29,133),
 (25,5,51,141,7,9,29,24,131),
 (29,7,43,122,-25,11,30,22,129),
 (32,9,42,120,-26,10,29,23,129),
 (37,18,44,132,22,4,26,28,131),
 (41,27,43,161,63,.5,24,32,134),
 (43,28,43,163,66,0,24,32,134)]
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
  P[n].rotation_quaternion=Q(axis,math.radians(deg*(1 if side=='_r' else -1)));key(n,1)
import json
samples=[]
for f in range(1,44):
 sc.frame_set(f)
 _,x,y,z,angle,tw,lx,ly,lz=interp(f)
 for n,k in [('spine_03',.45),('spine_04',.55)]:
  setq(n,R[P[n].parent.name].to_quaternion().inverted()@Q((0,0,1),math.radians(tw*k))@R[n].to_quaternion());key(n,f)
 bpy.context.view_layer.update()
 world('neck_01',R['neck_01'].to_quaternion());key('neck_01',f)
 rad=math.radians(angle)
 pitch=max(math.radians(-60),rad-math.radians(67))
 forward=V((0,-1,0));up=V((0,0,1))
 blade=forward*cos(rad)+up*sin(rad)
 along=forward*sin(rad)-up*cos(rad)
 center=V((-(x-5)*.69,-y,z))+along*6
 for side,sign in [('_r',-1),('_l',1)]:
  anchor=center-blade*(0 if sign<0 else 11.3)
  basis=axes(blade,along)@M.Rotation(-sign*.61,3,'Z')@M.Rotation(.14,3,'X')
  goal=anchor-basis@V((sign*3.1,7.75,0))
  cl,U,L,H=[n+side for n in ('clavicle','upperarm','lowerarm','hand')]
  raiseby=max(0,(goal.z-151)/40)
  move(cl,P[cl].head+V((sign*16,-6-raiseby*5,-2+raiseby*8)))
  A=P[U].head.copy();D=goal-A
  a=(B[U]-B[L]).length;b=(B[L]-B[H]).length
  length=min(D.length,a+b-.35);dir=D.normalized()
  if D.length>length+.05:print("limit",f,side,round(D.length-length,2))
  pole=V((sign*(1.15+raiseby),.1,-.72+raiseby*.5))
  v=unit(pole-dir*pole.dot(dir))
  t=(a*a-b*b+length*length)/(2*length)
  elbow=A+dir*t+v*math.sqrt(max(0,a*a-t*t))
  move(U,elbow);move(L,A+dir*length)
  rot=basis@handframe(side).transposed()
  world(H,rot.to_quaternion()@R[H].to_quaternion())
  for n in (cl,U,L,H):key(n,f)
 for n,src in [('ik_hand_gun','hand_r'),('ik_hand_r','hand_r'),('ik_hand_l','hand_l')]:
  P[n].matrix=P[src].matrix@R[src].inverted()@R[n]
  bpy.context.view_layer.update();key(n,f);P[n].keyframe_insert('location',frame=f,group=n)
 samples.append({n:list(P[n].head) for n in ('hand_r','hand_l','lowerarm_r','lowerarm_l','head','pelvis')})
(out/'poses.json').write_text(json.dumps(samples))
for fc in rig.animation_data.action.fcurves:
 for kp in fc.keyframe_points:kp.interpolation='LINEAR'
rig.animation_data.action.name='A_FP_SlashDown'
sc.frame_set(1)
bpy.ops.object.select_all(action='DESELECT');rig.select_set(True);bpy.context.view_layer.objects.active=rig
bpy.ops.export_scene.fbx(filepath=str(out/'A_FP_SlashDown.fbx'),use_selection=True,object_types={'ARMATURE'},add_leaf_bones=False,bake_anim=True,bake_anim_use_all_actions=False,bake_anim_use_nla_strips=False,bake_anim_simplify_factor=0,bake_anim_step=1,use_armature_deform_only=False,axis_forward='-Y',axis_up='Z')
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
def metal(name,rows,color,n=12):
 verts=[];faces=[]
 for i,(z,y,r,d) in enumerate(rows):
  for j in range(n):
   a=j*2*pi/n;verts.append((r*cos(a),y+d*sin(a),z))
   k=i*n+j;l=i*n+(j+1)%n
   if i:faces.append((k-n,l-n,l,k))
 faces.extend([tuple(reversed(range(n))),tuple(range(len(verts)-n,len(verts)))])
 data=bpy.data.meshes.new(name);data.from_pydata(verts,[],faces);data.materials.append(mat(name,color))
 obj=bpy.data.objects.new(name,data);sc.collection.objects.link(obj)
 obj.parent=rig;obj.parent_type='BONE';obj.parent_bone='hand_r'
 obj.matrix_world=grip
 return obj
sc.frame_set(1);bpy.context.view_layer.update()
hand=P['hand_r']
G=hand.matrix.to_3x3()@R['hand_r'].to_3x3().inverted()@handframe('_r')
grip=(G@M.Rotation(-.14,3,'X')@M.Rotation(-.61,3,'Z')).to_4x4();grip.translation=hand.head+G@V((-3.1,7.75,0))
metal('Grip',[(-20,0,1.65,1.85),(7,0,1.65,1.85)],(.012,.018,.033))
gold=(.72,.285,.054)
for i in [-20,-5,6]:metal('Band',[(i,0,1.74,1.9),(i+.85,0,1.74,1.9)],gold)
metal('Guard',[(6.8,0,4.7,4.7),(7.2,0,5,5),(7.7,0,4.7,4.7)],(.042,.05,.076),32)
metal('Rim',[(7.2,0,5.04,5.04),(7.4,0,5.04,5.04)],gold,32)
metal('Collar',[(7.7,0,.68,2),(11,0,.5,1.8)],gold,8)
metal('Blade',[(11+4*i,-.012*i*i,.47,1.85-.027*i) for i in range(18)]+[(84,-6,.025,.08)],(.53,.69,.88),4)
metal('Edge',[(11+4*i,1.6-.027*i-.012*i*i,.11,.34) for i in range(18)]+[(84,-6,.02,.07)],(.93,.99,1),4)
sc.world=bpy.data.worlds.new('Studio');sc.world.color=(.045,.06,.085)
bpy.ops.object.camera_add(location=(0,-12,168))
cam=sc.camera=bpy.context.object;cam.rotation_euler=(math.pi/2,0,math.pi);cam.data.angle=math.pi/2;cam.data.clip_start=1
sc.render.engine='BLENDER_WORKBENCH'
sh=sc.display.shading;sh.light='STUDIO';sh.color_type='MATERIAL';sh.show_cavity=True;sh.cavity_type='WORLD';sh.show_specular_highlight=True
sc.display.render_aa='8';sc.render.resolution_x=1280;sc.render.resolution_y=720;sc.render.resolution_percentage=100
sc.view_settings.view_transform='Standard'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Slash.blend'))
for f in [1,12,22,24,30]:
 sc.frame_set(f);sc.render.filepath=str(out/(str(f)+'.png'));bpy.ops.render.render(write_still=True)
