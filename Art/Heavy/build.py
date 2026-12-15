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

for o in list(sc.objects):
 if o!=rig:bpy.data.objects.remove(o,do_unlink=True)
rig.name='root'
random.seed(43)
verts=[];faces=[];colors=[];groups={}
stone=(.042,.034,.052);ash=(.092,.075,.09);coal=(.014,.009,.018);rust=(.13,.033,.024)
fire=(1,.105,.004);gold=(1,.49,.038);red=(.68,.016,.002)
def tube(b,rows,c=stone,n=8,k=.085,ref=(0,1,0)):
 start=len(verts)
 for i,(x,y,z,a,d,*opts) in enumerate(rows):
  C=opts[0] if opts else c
  w=opts[1] if len(opts)>1 else b
  t=(V(rows[min(i+1,len(rows)-1)][:3])-V(rows[max(i-1,0)][:3])).normalized()
  u=V(ref).cross(t)
  if u.length<.05:u=V((1,0,0)).cross(t)
  u.normalize(); v=t.cross(u)
  for j in range(n):
   ang=2*pi*j/n
   P=V((x,y,z))+(u*a*cos(ang)+v*d*sin(ang))*(1+random.uniform(-k,k))
   idx=len(verts)
   for bone,f in (w if isinstance(w,dict) else {w:1}).items():groups.setdefault(bone,[]).append((idx,f))
   verts.append((s*P.x,P.y,P.z))
   val=random.uniform(.73,1)
   colors.append(tuple(l*val for l in C)+(float(C[0]>.3),))
   h=start+i*n
   if i:
    l=h+(j+1)%n
    faces.append([idx-n,l-n,l,idx][::s])
 h=start+(len(rows)-1)*n
 faces.extend([list(range(start,start+n))[::-s],list(range(h,h+n))[::s]])
def line(b,pts,c=fire,n=5):
 tube(b,[(*r[:3],r[3],r[3]) for r in pts],c,n)
s=1

p='pelvis';a,b,c,d,e=['spine_0'+str(i) for i in range(1,6)];h='head'
tube(p,[(0,-2,84,6,7),(0,-2,94,18,14),(0,-2,101,16,12,stone,a),(0,-3,108,14,11,coal,b),(0,-4,115,16,12,stone,c),(0,-3,124,23,14,coal,d),(0,-1,136,28,17,stone,d),(0,1,145,27,14,stone,e),(0,1,151,18,12,coal,e),(0,0,158,10,9,stone,'neck_01'),(0,-2,166,8,7,coal,h)],coal,16)
tube(h,[(0,-10,152,2,4),(0,-7,157,7,8),(0,-5,164,10,10),(0,-4,172,11,10),(0,-2,180,8,8),(0,1,186,3,4),(0,4,191,.2,.3)],stone,12)
tube(h,[(0,-15,163,1.3,1.4),(0,-15,168,2,2),(0,-12,175,3,4),(0,-9,180,2,3),(0,-3,187,.1,.2)],ash,7)
line(h,[(0,-16,170,.15),(0,-15.8,175,.6),(0,-12,180,.1)],fire)
tube(h,[(0,-14,149,.1,.2),(0,-14,155,4,3),(0,-13,158,5,3),(0,-12,159,4,2)],stone)
tube(d,[(0,-18,124,.2,.2),(0,-19,135,4,3),(0,-17,140,2,2),(0,-15,144,.1,.2)],fire,6)
line(d,[(0,-21,130,.1),(0,-22,136,1.5),(0,-19,140,.1)],gold)
for s,side in [(1,'_l'),(-1,'_r')]:
 U,L,H,T,K,F=[name+side for name in ('upperarm','lowerarm','hand','thigh','calf','foot')]
 # Crown
 tube(h,[(6,-3,172,6,7),(12,-3,176,6.6,6),(15,-3,177,6,5.9,red),(16,-3,177.5,6.7,6.2),(21,-2,180,5.1,5),(22,-2,180.7,5.4,5.4,ash),(29,0,184,4,4),(32,1,186,3.8,3.5),(36,3,191,2.4,2.3),(38,4,199,.05,.05)],stone,10)
 line(h,[(9,-9,174,.1),(13,-9.6,176,.65),(19,-7.7,178,.3),(22,-7.6,180,.1)],fire)
 line(h,[(6,1,175,4),(12,4,183,2.5),(14,7,191,.05)],coal,7)
 line(h,[(1,-15,166,1.8),(6,-13,168,3.1),(12,-9,171,.2)],coal)
 line(h,[(1,-16.6,166,.08),(4,-16,167,1.15),(8.5,-14,169,.06)],gold,6)
 line(h,[(.6,-16,167,.4),(5,-15,170,2.4),(11,-11,174,3),(16,-6,177,.2)],stone,7)
 line(h,[(3,-14,161,.3),(8,-12,164,2.2),(13,-6,168,.1)],ash,6)
 line(h,[(2,-15,153,.1),(7,-11,158,2.4),(10,-7,165,.3)],coal,6)
 line(h,[(0,-15.4,160,.8),(4,-15,160,1.3),(8,-12,162,.15)],red)
 for j in range(4):
  x=1+j*1.5;y=-16+j*.44
  line(h,[(x,y,162+.24*j,.84),(x-.4,y-.6,159.6-(j==2)*1.6,.04)],gold if j==2 else fire)
 # chest, flanks and back
 tube(e,[(3,2,158,4,5),(12,4,152,9,10),(22,4,145,11,11)],stone,10)
 tube(d,[(1,-14,136,5,4),(6,-15,137,9,6.7),(14,-13,139,10,7),(21,-9,142,8,6),(26,-4,146,3,3)],stone,12)
 line(d,[(1,-20,130,.3),(7,-20,128,1),(14,-17.8,130,.65),(18,-16,133,1),(24,-11,137,.09)],fire)
 line(d,[(2,-18,141,.1),(8,-20,143,.55),(13,-19,144,.25),(21,-14,146,.05)],red)
 for j,w in enumerate([d,c,b,a]):
  z=123-7*j;y=-16+j*.8
  tube(w,[(1,y,z-1,2.7,2),(5,y,z,4.7,3.7),(10-j,y+2,z+2,3,3),(14-j,y+5,z+4,.3,.2)],stone)
  line(w,[(1,y-2,z-4,.1),(5,y-3,z-4,.6),(10-j,y,z-2,.35),(14-j,y+3,z+1,.05)],fire if j<2 else red)
  line(w,[(9-j,-13,z-4,.2),(15-j,-9,z,3.8),(22-2*j,-4,z+7,.1)],stone,7)
 tube(d,[(8,5,111,1,2),(12,6,126,8,6),(14,10,141,12,9),(16,7,149,5,6)],stone,10)
 for j in range(3):
  z=126+8*j
  line(d,[(1,15,z-5,.2),(8,17,z,1),(14,19,z+3,.6),(19,16,z+6,.1)],fire)
 tube(p,[(5,0,85,5,7),(10,2,94,10,12),(15,0,103,7,8),(19,2,111,.1,.1)],stone)

 # arms
 tube(U,[(15,2,149,7,9,stone,{e:.4,U:.6}),(21,2,143,13,13),(27,1,135,12,12),(32,1,127,10,9),(35,2,121,8,8,coal,{U:.5,L:.5}),(37,0,117,6,6,coal,L)],stone,12)
 tube(U,[(18,3,138,9,10),(24,2,141,16,16),(26,3,147,15,16),(26,4,154,12,12),(28,5,160,6,6),(32,6,166,.2,.2)],stone,12,.14)
 for j in range(3):
  x=21+6*j
  line(U,[(x,2,149,6),(x+3,4,156,4.7),(x+8,8,168-j*4,.09)],stone,8)
 line(U,[(22,-11,150,.1),(27,-14,146,1.3),(32,-13,149,.6),(35,-10,148,.65),(40,-4,145,.1)],fire)
 line(U,[(20,-9,143,.2),(25,-10,138,5),(30,-9,130,5),(34,-6,122,.3)],stone,8)
 line(U,[(21,-10,138,.1),(24,-14,135,.6),(29,-14,131,1),(32,-11,124,.1)],red)
 tube(L,[(34,3,124,6,6),(37,-1,118,10,10),(41,-6,114,11,11),(45,-12,108,8,8),(48,-16,104,5,6,coal,{L:.5,H:.5})],stone,12)
 for j in range(2):
  line(L,[(46,-12,106,2),(47+j*2,-6,114,6-j),(46+j*4,2,123,4-j),(45+j*8,9,136-j*7,.1)],stone,7)
 line(L,[(34,-7,122,.1),(38,-12,118,1),(40,-15,115,.45),(44,-18,111,1),(48,-20,104,.1)],fire)
 tube(H,[(47,-15,105,4,4),(50,-20,101,7.4,5.6),(51,-24,99,6,4),(51,-25,98,4,3)],coal,9)
 for f in ['thumb','index','middle','ring','pinky']:
  names=[f+'_0'+str(i)+side for i in [1,2,3]]
  P=[B[name].copy() for name in names]
  for pt in P:pt.x*=s
  tip=P[-1]+(P[-1]-P[-2])*.9
  tube(H,[(*pt,r,r,stone,w) for pt,r,w in zip(P+[tip,tip+V((-2.8,0,-5))],[2.1,1.95,1.7,1.38,.05],names+names[-1:]*2)],stone,6)
 line(L,[(51,-2,119,.1),(53,-6,116,.85),(51,-11,113,.65),(52,-14,110,1),(50,-19,105,.1)],fire)
 line(L,[(40,-13,120,.1),(43,-16,116,.95),(43,-18,113,.45),(48,-20,108,.1)],red)
 line(H,[(53,-18,105,.1),(54,-21,103,.6),(55,-24,100,.1)],fire)
 # legs
 tube(T,[(10,-2,99,8,9,coal,{p:.5,T:.5}),(11,-2,89,11,13),(12,-4,79,11,13),(13,-5,67,9,10),(12,-3,54,7,8),(12,-2,50,7,7,coal,{T:.5,K:.5}),(12,-1,46,6,6,coal,K)],stone,12)
 line(T,[(15,-10,96,.1),(14,-14,84,5),(12,-14,75,5),(11,-11,60,.2)],stone,8)
 line(T,[(7,-12,94,.1),(10,-17,84,.95),(8,-16,79,.45),(10,-17,73,.8),(12,-14,66,.05)],fire)
 line(T,[(16,-8,64,.1),(20,-6,78,4),(20,-3,89,4),(25,1,99,.1)],stone,7)
 tube(K,[(12,-3,53,6,7),(13,-1,46,8,8),(14,2,38,9,10),(14,3,29,7,8),(14,1,14,5,6),(14,1,8,5,5,coal,{F:.6,K:.4})],stone,10)
 tube(K,[(13,-8,38,.3,.3),(12,-9,48,7,5),(12,-8,54,7,5),(13,-7,60,1,1)],ash,7)
 line(K,[(14,-6,12,.2),(14,-7,24,3),(13,-8,38,4),(13,-10,46,.2)],stone,7)
 line(K,[(17,-4,17,.15),(17,-7,29,.7),(19,-6,35,.4),(18,-8,42,.9),(19,-9,52,.1)],fire)
 line(K,[(19,1,33,3),(21,2,41,4),(24,5,54,.1)],stone,7)
 line(K,[(7,-11,53,.1),(12,-14,49,.75),(16,-13,51,.1)],red)
 tube(F,[(14,-3,.5,8,12),(14,-3,5,9,12),(14,-1,11,7,8),(14,1,16,5.5,6)],coal,10)
 for j in [-1,0,1]:
  x=15+5*j
  tube('ball'+side,[(x,-9,5,3.8,4),(x,-15,4,3.3,3.6),(x+.7*j,-21+abs(j)*2,1.1,.35,.3)],stone,7,ref=(0,0,1))
s=1
for i in range(5):
 z=115+i*9
 line([c,d,d,e,e][i],[(0,8,z,4),(0,15,z+3,3.2),(0,22+i,z+8,.1)],stone,7)

m=bpy.data.meshes.new('Cinder')
m.from_pydata(verts,[],faces);m.update()
o=bpy.data.objects.new('SKM_HeavyCinder',m);sc.collection.objects.link(o)
col=m.color_attributes.new(name='Heat',type='BYTE_COLOR',domain='POINT')
for i,C in enumerate(colors):col.data[i].color=C
for name,items in groups.items():
 assert name in B,name
 g=o.vertex_groups.new(name=name)
 for i,w in items:g.add([i],w,'REPLACE')
o.parent=rig;o.modifiers.new('Manny','ARMATURE').object=rig
mat=bpy.data.materials.new('M_Cinder');mat.use_nodes=True;m.materials.append(mat)
nodes=mat.node_tree.nodes;link=mat.node_tree.links.new
shader=nodes.get('Principled BSDF')
attr=nodes.new('ShaderNodeVertexColor');attr.layer_name='Heat';attr.location=(-600,60)
mul=nodes.new('ShaderNodeMath');mul.operation='MULTIPLY';mul.inputs[1].default_value=5;mul.location=(-340,-220)
link(attr.outputs[0],shader.inputs['Base Color']);link(attr.outputs[0],shader.inputs['Emission Color'])
link(attr.outputs[1],mul.inputs[0]);link(mul.outputs[0],shader.inputs['Emission Strength'])
shader.inputs['Roughness'].default_value=.47
bpy.ops.object.select_all(action='DESELECT');o.select_set(True);rig.select_set(True);bpy.context.view_layer.objects.active=o
print('stats',len(verts),sum(len(f)-2 for f in faces),len(groups),[b.name for b in rig.data.bones if not b.parent])
bpy.ops.export_scene.fbx(filepath=str(out/'SKM_HeavyCinder.fbx'),use_selection=True,object_types={'ARMATURE','MESH'},add_leaf_bones=False,bake_anim=False,apply_unit_scale=True,use_armature_deform_only=False,axis_forward='-Y',axis_up='Z',colors_type='SRGB')
sc.world=bpy.data.worlds.new('Dusk');sc.world.color=(.036,.046,.078)
def aim(obj,pt=(0,0,100)):obj.rotation_euler=(V(pt)-obj.location).to_track_quat('-Z','Y').to_euler()
for pos,power,tint in [((-170,-240,300),1950000,(1,.78,.6)),((80,120,240),3100000,(.46,.65,1)),((-140,70,120),1600000,(1,.14,.026)),((160,-165,125),540000,(.52,.62,1))]:
 bpy.ops.object.light_add(type='AREA',location=pos);lamp=bpy.context.object;lamp.data.energy=power;lamp.data.color=tint;lamp.data.shape='DISK';lamp.data.size=125;aim(lamp)
bpy.ops.object.camera_add(location=(135,-500,143));cam=sc.camera=bpy.context.object;cam.data.lens=83;aim(cam)
sc.render.engine='CYCLES';sc.cycles.samples=6;sc.cycles.use_denoising=True
sc.render.resolution_x=720;sc.render.resolution_y=960;sc.render.resolution_percentage=100
sc.render.filepath=str(out/'Heavy.png')
sc.use_nodes=True;nt=sc.node_tree;gl=nt.nodes.new('CompositorNodeGlare');gl.glare_type='FOG_GLOW';gl.size=7
nt.links.new(nt.nodes.get('Render Layers').outputs[0],gl.inputs[0]);nt.links.new(gl.outputs[0],nt.nodes.get('Composite').inputs[0])
bpy.ops.object.select_all(action='DESELECT');o.select_set(True);bpy.context.view_layer.objects.active=o
for area in bpy.context.screen.areas:
 if area.type=='VIEW_3D':
  space=area.spaces.active;space.overlay.show_overlays=False;space.shading.color_type='VERTEX';space.region_3d.view_distance=300;space.region_3d.view_location=(0,0,100);space.region_3d.view_rotation=cam.rotation_euler.to_quaternion()
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Heavy.blend'))
bpy.ops.render.render(write_still=True)
