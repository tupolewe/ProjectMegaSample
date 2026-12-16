"""Rebuild in Blender 4.0 from the existing FPS block, using its grip and camera."""
from pathlib import Path
import bpy, math, json
from mathutils import Vector as V, Matrix as M, Quaternion as Q

out=Path(__file__).resolve().parent
bpy.ops.wm.open_mainfile(filepath=str(out.parent/'Block/Block.blend'))
sc=bpy.context.scene
rig=next(o for o in sc.objects if o.type=='ARMATURE')
P=rig.pose.bones
sc.frame_set(13)
bpy.context.view_layer.update()
base={b.name:b.matrix.copy() for b in P}
source=rig.animation_data.action
source.use_fake_user=True
rig.animation_data_clear()
prop=next(o for o in sc.objects if o.parent==rig and o.parent_type=='BONE' and o.parent_bone=='hand_r')
pivot=rig.matrix_world.inverted() @ prop.matrix_world @ V((85,0,13.5))
print('pivot',pivot,'camera',sc.camera.location)
sc.render.fps=60
sc.frame_start=1
sc.frame_end=11
sc.timeline_markers.clear()
for f,n in [(1,'Hold'),(3,'Impact'),(7,'Rebound'),(11,'Hold')]:
 sc.timeline_markers.new(n,frame=f)
# Recoil is fast. Rotation peaks slightly after the translation, then damps out.
push=[0,.70,1,.89,.53,.105,-.145,-.12,-.042,.002,0]
turn=[0,.56,.98,1,.66,.16,-.18,-.16,-.06,.005,0]
def apply(n,mat):
 P[n].matrix=mat
 bpy.context.view_layer.update()
def arm(side,delta):
 U,L,H=('upperarm_'+side,'lowerarm_'+side,'hand_'+side)
 a,b,c=(base[n].translation for n in (U,L,H))
 goal=delta@base[H]
 d=goal.translation-a
 r=d.length
 axis=d.normalized()
 x=(r*r+(b-a).length_squared-(c-b).length_squared)/(2*r)
 h=math.sqrt((b-a).length_squared-x*x)
 # Rotate the bend plane with the wrist target. Keep the elbow on the same side.
 pole=(c-a).rotation_difference(d)@(b-a)
 elbow=a+x*axis+h*(pole-axis*pole.dot(axis)).normalized()
 for n,start,end in [(U,b-a,elbow-a),(L,c-b,goal.translation-elbow)]:
  q=start.rotation_difference(end)@base[n].to_quaternion()
  apply(n,M.Translation(P[n].head)@q.to_matrix().to_4x4())
 assert (P[H].head-goal.translation).length<.001
 apply(H,goal)
base_quats={b.name:b.rotation_quaternion.copy() for b in P}
for f,(p,r) in enumerate(zip(push,turn),1):
 for b in P:
  if b.name in ('upperarm_r','lowerarm_r','hand_r','upperarm_l','lowerarm_l','hand_l'):
   apply(b.name,base[b.name])
 if p or r:
  rotation=M.Rotation(math.radians(-15.5*r),4,'Y')@M.Rotation(math.radians(-8.3*r),4,'Z')@M.Rotation(math.radians(3.8*p),4,'X')
  delta=M.Translation(pivot+V((-1.95,3.8,-1.9))*p)@rotation@M.Translation(-pivot)
  for s in ('r','l'):arm(s,delta)
  for n in ['ik_hand_gun','ik_hand_r','ik_hand_l']:apply(n,delta@base[n])
 else:
  for n in ['ik_hand_gun','ik_hand_r','ik_hand_l']:apply(n,base[n])
 for b in P:
  if b.rotation_quaternion.dot(base_quats[b.name])<0:b.rotation_quaternion=-b.rotation_quaternion
  for path in ('rotation_quaternion','location'):b.keyframe_insert(path,frame=f,group=b.name)
rig.animation_data.action.name='A_FP_Block_Deflect'
for fc in rig.animation_data.action.fcurves:
 for k in fc.keyframe_points:k.interpolation='LINEAR'
samples=[]
grip=base['hand_r'].inverted()@base['hand_l']
for f in range(1,12):
 sc.frame_set(f)
 delta=grip.inverted()@P['hand_r'].matrix.inverted()@P['hand_l'].matrix
 assert delta.translation.length < .002 and abs(delta.to_quaternion().w)>.99999
 samples.append({n:list(P[n].head) for n in ('hand_r','hand_l','lowerarm_r','lowerarm_l','head','pelvis')})
 if f in (1,11):
  assert max((b.head-base[b.name].translation).length for b in P)<.002
(out/'poses.json').write_text(json.dumps({'Deflect':samples}))
bpy.ops.object.select_all(action='DESELECT')
rig.select_set(True)
bpy.context.view_layer.objects.active=rig
sc.frame_set(1)
bpy.ops.export_scene.fbx(filepath=str(out/'A_FP_Block_Deflect.fbx'),use_selection=True,object_types={'ARMATURE'},add_leaf_bones=False,bake_anim=True,bake_anim_use_all_actions=False,bake_anim_use_nla_strips=False,bake_anim_simplify_factor=0,bake_anim_step=1,use_armature_deform_only=False,axis_forward='-Y',axis_up='Z')
sc.render.resolution_percentage=100
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'BlockDeflect.blend'))
sc.render.resolution_percentage=50
for f in (1,3,4,7):
 sc.frame_set(f);sc.render.filepath=str(out/(str(f)+'.png'));bpy.ops.render.render(write_still=True)
