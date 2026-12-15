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
black=(.006,.009,.014,.72);rub=(.012,.018,.026,.55);navy=(.009,.023,.058,.37);blue=(.019,.045,.093,.4)
iron=(.035,.045,.062,.35);steel=(.13,.16,.19,.3);chrome=(.26,.31,.34,.28);glass=(.004,.012,.023,.14)
ice=(.025,.69,1,.18);dim=(.01,.36,.83,.24);cloth=(.012,.016,.026,.82);fire=rub
def tube(b,rows,c=iron,n=8,k=.006,ref=(0,1,0)):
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
   val=random.uniform(.96,1)
   colors.append(tuple(l*val for l in C[:3])+(C[3],))
   h=start+i*n
   if i:
    l=h+(j+1)%n
    faces.append([idx-n,l-n,l,idx][::s])
 h=start+(len(rows)-1)*n
 faces.extend([list(range(start,start+n))[::-s],list(range(h,h+n))[::s]])
def line(b,pts,c=fire,n=5):
 tube(b,[(*r[:3],r[3],r[3]) for r in pts],c,n)
s=1

def plate(w,poly,y,depth,C,bevel=.35,slant=0,rise=0):
 # chamfered panel in XZ
 n=len(poly);o=len(verts)
 if sum(x*z2-x2*z for (x,z),(x2,z2) in zip(poly,poly[1:]+poly[:1]))<0:poly=poly[::-1]
 X=sum(x for x,z in poly)/n;Z=sum(z for x,z in poly)/n
 dx=max(abs(x-X) for x,z in poly);dz=max(abs(z-Z) for x,z in poly)
 for i,(r,off) in enumerate([(0,depth),(0,min(bevel,depth*.6)),(bevel,0)]):
  for j,(x,z) in enumerate(poly):
   x+=(X-x)*min(.44,r/dx);z+=(Z-z)*min(.44,r/dz)
   idx=len(verts);groups.setdefault(w,[]).append((idx,1))
   verts.append((s*x,y+off+slant*(x-X)+rise*(z-Z),z));colors.append(C)
   if i:
    l=o+i*n+(j+1)%n;faces.append([idx-n,l-n,l,idx][::s])
 faces.extend([list(range(o,o+n))[::-s],list(range(o+2*n,o+3*n))[::s]])
def box(w,x,y,z,W,H,D,C,r=.45,**kw):
 a=W/2;b=H/2;r=min(r,a*.6,b*.6)
 plate(w,[(x-a+r,z-b),(x+a-r,z-b),(x+a,z-b+r),(x+a,z+b-r),(x+a-r,z+b),(x-a+r,z+b),(x-a,z+b-r),(x-a,z-b+r)],y,D,C,r*.72,**kw)
def disc(w,x,y,z,r,C,depth=.6,n=12):
 tube(w,[(x,y+depth,z,r,r),(x,y+.12,z,r,r),(x,y,z,.85*r,.85*r)],C,n,0,(0,0,1))
def band(w,P,Q,t,r,width,C,ratio=1,n=12):
 P=V(P);Q=V(Q);A=P.lerp(Q,t);v=(Q-P).normalized()
 tube(w,[(*(A+v*width*f),r*k,r*k*ratio) for f,k in [(-.5,.95),(-.39,1),(.39,1),(.5,.95)]],C,n)
p='pelvis';a,b,c,d,e=['spine_0'+str(i) for i in range(1,6)];h='head'
tube(p,[(0,-2,85,7,7),(0,-2,91,16,11),(0,-2,99,16,12),(0,-3,103,15,11,black,a),(0,-4,109,14,11,cloth,b),(0,-4,116,15,12,cloth,c),(0,-3,123,18,13,black,d),(0,-1,136,21,14,cloth,d),(0,1,145,21,12,cloth,e),(0,1,150,15,9,black,e),(0,0,154,7,7,black,'neck_01'),(0,-1,164,7,7,black,h)],cloth,20)
# helmet shell, visor, respirator
tube(h,[(0,-4,155,5,7),(0,-2,159,9,10),(0,-2,166,10,11),(0,-1,174,10.6,11.4),(0,-1,180,8,9),(0,-1,182,5,6)],black,20)
tube(h,[(0,-3,163,9,10),(0,-3,165,10,11.4),(0,-3,171,10.6,12),(0,-3,174,10,11)],glass,24)
tube(h,[(0,-2,171,11.1,13.6),(0,-2,171.6,11.7,14.1),(0,-2,173,11.8,14),(0,-1.7,176,11.2,13),(0,-1.3,179.6,9.5,11),(0,-1,182,6.6,8),(0,-1,183.3,3.8,4.7),(0,-1,183.6,1,1.4)],navy,24)
tube(h,[(0,-2,170.8,11.1,13.8),(0,-2,171.1,11.7,14.3),(0,-2,171.6,11.85,14.4)],iron,24)
plate(h,[(-5,164),(0,168),(5,164),(4,159),(2,156),(-2,156),(-4,159)],-16.5,6,iron,.65,0,-.09)
plate(h,[(-3.5,164),(0,166.5),(3.5,164),(2,158),(-2,158)],-17,1,rub,.35)
for j in range(5):box(h,0,-17.35,159+j*1.1,3+j*.5,.53,.45,black,.12)
box(h,0,-16.5,173,4.5,2,2,iron)
box(h,0,-16.65,173,2.4,.48,.3,steel)
# raised collar
tube(e,[(0,1,146,16,13),(0,1,150,16.3,13.8),(0,1,156,15,12),(0,1,157,14.6,11.9),(0,1,157.5,13,10),(0,1,154,12,9)],rub,20)
for s,side in [(1,'_l'),(-1,'_r')]:
 U,L,H,T,K,F=[name+side for name in ('upperarm','lowerarm','hand','thigh','calf','foot')]
 for x,y,z,r in [(3.7,-14.9,168.25,1.02),(6.3,-13.7,168.9,.78),(5.5,-14,166.8,.58)]:
  disc(h,x,y,z,r*1.45,iron,2);disc(h,x,y-.22,z,r*1.19,black);disc(h,x,y-.45,z,r*.84,ice)
 line(h,[(.5,-15.65,169.5,.38),(5,-15.2,170.5,.55),(9,-11,171.6,.6),(11,-6,172,.48)],iron,7)
 plate(h,[(4,164),(9,166),(10,163),(6,157),(3,157)],-12.5,6,navy,.42,.68)
 disc(h,6,-14,161,2.4,black,4);disc(h,6,-14.3,161,1.97,steel);disc(h,6,-14.5,161,1.6,rub)
 for j in range(3):box(h,6,-14.7,160.2+j*.8,2,.36,.3,black)
 for x,r,col in [(10.5,4.7,rub),(11.6,4,iron),(12,3,navy),(12.3,1.7,black)]:
  line(h,[(x-1.6,0,166,r),(x,0,166,r),(x+.2,0,166,r*.87)],col,12)
 line(h,[(10,-5,172,.6),(10,-4,177,.65),(8,-3,181,.55),(5,2,183,.22)],iron,7)
 line(h,[(11,2,166,.55),(11,6,161,.55),(9,8,156,.55),(8,7,151,.55)],steel,8)

 plate(h,[(0,169),(10,171.7),(9,173),(0,171.5)],-15.35,2,rub,.18,.38)
 line(h,[(1,-16.2,170,.28),(5,-15.65,171,.32),(9,-12,172,.35)],steel,8)
 line(h,[(10,-3,173,.34),(9,-4,179,.37),(5,-5,182.4,.33),(4,3,183,.2)],rub,8)

 # harness
 tube(e,[(14,1,145,8,11),(13,1,149,8,10),(10,1,154,6,9),(9,1,157,5,8)],cloth,12)
 for j in range(3):disc(e,8+j*2.35,-10+j*.6,154,.7,steel,4)
 plate(d,[(.6,144),(9,148),(18,145),(21,135),(14,127),(5,125),(.6,130)],-16.6,8,navy,.85,.21,.08)
 plate(d,[(2,142),(10,145),(15,142),(16,136),(11,130),(5,129),(2,132)],-18,3,iron,.55,.18,.06)
 plate(d,[(3,141),(9,143),(13,141),(13,137),(9,132),(6,132),(3,134)],-18.7,1.7,rub,.5,.18)
 for j in range(3):
  x=5+j*2
  plate(d,[(x,136),(x+1,136),(x+3,140),(x+2,140)],-19.3+j*.31,1,steel if s<0 else blue,.14)
 line(d,[(18,-9,127,1.6),(18,-13,137,1.6),(14,-13,146,1.6),(14,-7,151,1.6),(14,4,151,1.6)],black,8)
 box(d,15,-16,142,5,6,4,rub,slant=.24)
 box(d,15,-16.5,142,4,3.8,1,steel,slant=.24)
 box(d,15,-16.9,142,2.9,2,1,black,slant=.24)
 for x,z in [(3,144),(14,130),(19,137)]:disc(d,x,-17.4+.22*(x-10),z,.54,steel,1.6,8)
 for j in range(3):
  z=123-j*6;w=[d,c,b][j]
  plate(w,[(.4,z+3),(15-j,z+6),(16-j,z),(4,z-2),(.4,z-1)],-17+j*.3,5,iron if j==0 else rub,.55,.24)
  box(w,13-j,-15.5,z,4,3.8,3,black,.4,slant=.35)
 line(e,[(9,-9,153,.86),(7,-11,151,.86),(4,-12.7,149,.86),(1,-13.3,149,.86)],iron,8)
 line(d,[(16,-11,146,1.12),(19,-14,142,1.12),(20,-13,134,1.12),(19,-12,129,1.12),(16,-12,127,1.12)],black,10)
 for j in range(3):disc(d,3+j*1.6,-19.4+j*.3,132-j*.4,.39,steel,1.1,8)
 # utility belt
 box(p,10,-16,102,8.6,11,6,cloth,.8,slant=.38)
 box(p,10,-16.6,104.5,8.8,5.5,2,rub,.65,slant=.38)
 box(p,10,-17.1,102,2.7,6,2,black)
 box(p,10,-17.6,101,2.3,1.8,1,iron)
 box(p,17,-6,101,5.6,9,10,black)
 # arms
 A=(19,2.56,143.6);E=(35,1.91,120.9);W=(47.77,-15.7,104.47)
 tube(U,[(16,2,146,6,7,black,{U:.65,e:.35}),(20,2,143,9,10),(25,2,137,9,9),(28,2,131,7.8,8),(32,1,126,7.2,7.6),(35,2,121,6.6,6.7,black,{U:.5,L:.5}),(37,0,119,5,6,cloth,L)],cloth,16,.028)
 tube(U,[(24,2,138,10.5,10.6),(24,2,139,11.4,11.6),(23,2,145,11.5,11.8),(21,2,149,10,10),(20,2,151.6,7,8),(20,2,152.1,5,6)],navy,16)
 plate(U,[(17,146),(24,150),(31,146),(35,139),(31,133),(24,135)],-9.2,6,iron,.6,.1)
 plate(U,[(19,146),(24,148.5),(30,145),(32,140),(30,135),(25,137)],-9.85,2,navy,.5,.1)
 for z in [140,142]:
  plate(U,[(24,z+1),(28,z-1),(31,z+1),(31,z),(28,z-2),(24,z)],-10,1,chrome if s==1 else blue,.09,.11)
 band(U,A,E,.61,8.5,3,rub);band(U,A,E,.72,7.95,1,iron)
 for j in range(3):band(U,A,E,.79+.079*j,7.55-j*.25,1.75,cloth)
 tube(L,[(34,3,122,6,6),(37,-1,118,7.2,7.3),(41,-6,114,7.6,7.8),(45,-12,108,5.8,6),(48,-16,104,4.7,4.6,rub,{L:.5,H:.5})],cloth,14)
 band(L,E,W,.16,7.6,4,black)
 band(L,E,W,.48,7.9,11,navy)
 band(L,E,W,.32,8.2,1.4,iron)
 band(L,E,W,.74,6.4,3,rub)
 band(L,E,W,.89,5.7,4,black)
 for j in range(3):band(L,E,W,.42+.09*j,8.05,1,iron,1,16)
 tube(H,[(47,-15,105,4,4),(49,-19,102,5.5,4),(51,-23,99,5,3.2),(51,-24,98,4,2.6)],black,12)
 line(H,[(51,-16,105,2),(53,-20,102,3),(53,-23,100,2)],iron,8)
 for f in ['thumb','index','middle','ring','pinky']:
  names=[f+'_0'+str(i)+side for i in [1,2,3]]
  P=[B[name].copy() for name in names]
  for pt in P:pt.x*=s
  tip=P[-1]+(P[-1]-P[-2])*.9
  tube(H,[(*pt,r,r,rub,w) for pt,r,w in zip(P+[tip,tip+(tip-P[-1])*.28],[1.45,1.31,1.16,.94,.55],names+names[-1:]*2)],black,8)
  band(names[0],P[0],P[1],.43,1.48,1.65,iron,1,8)

 # lower body
 hip=(10,-2.5,94);knee=(12.3,-2.6,50);ank=(14,1,8)
 tube(T,[(10,-2,99,7,9,black,{p:.5,T:.5}),(10,-2,91,9.5,11),(11,-3,81,9.4,11),(12,-4,69,8.7,9),(12,-3,59,7.7,8),(12,-3,51,6.6,7,black,{T:.5,K:.5}),(12,-1,47,5.5,6,black,K)],cloth,16,.037)
 band(T,hip,knee,.34,9.95,3.8,black,1.18,16)
 band(T,hip,knee,.63,9.2,3.2,black,1.12,16)
 box(T,17,-12.5,73,9.6,18,8,rub,.85,slant=.53)
 box(T,17,-13.1,74,8.7,15,2,navy,.75,slant=.53)
 for z in [70,73,76]:box(T,17,-13.6,z,5,1.1,1,iron,.25,slant=.53)
 for j in range(3):band(T,hip,knee,.73+.068*j,8.15-j*.33,2.4,cloth,1.05)
 tube(K,[(12,-3,55,6,6),(13,-1,46,7,7),(14,1,37,7.4,8.5),(14,2,29,6.5,7.2),(14,1,14,5,6),(14,1,8,5,5,black,{F:.6,K:.4})],black,14)
 band(K,knee,ank,.1,7.8,4,iron);band(K,knee,ank,.36,7.9,3,rub,1.2)
 plate(K,[(5,54),(8,58),(17,58),(20,54),(18,45),(12,42),(7,45)],-12,7,iron,.85)
 plate(K,[(6,53),(10,56),(16,56),(18,52),(16,46),(12,44),(8,47)],-13,2,navy,.55)
 box(K,12,-13.5,51,7,1,1,steel)
 plate(K,[(7,41),(13,38),(20,41),(19,31),(17,20),(11,18),(8,28)],-8,6,navy,.72,0,-.12)
 plate(K,[(11,36),(16,36),(16,24),(13,21)],-9,3,iron,.48,0,-.12)
 for j in range(3):band(K,knee,ank,.74+j*.067,6.35-j*.15,2.4,rub,1.12)
 tube(F,[(14,-5,.45,7.3,14),(14,-5,1,7.7,14.4),(14,-5,3.7,7.7,14.4),(14,-5,4,7.4,14,rub),(14,-5,7,7.1,13.7,rub),(14,-3,10,6.6,10),(14,0,13,6,7)],black,16)
 tube('ball'+side,[(14.6,-13,1,7,8),(14.6,-13,3,7.3,8.4),(14.6,-13,4,7.3,8.4,iron),(14.6,-13,7,7,8,iron),(14.6,-13,8,6,7,iron),(14.6,-13,9,5,6,iron)],black,16)
 for j in range(3):box(F,14,-13+j*2,9+j*1.6,9,1.35,3,black)
 line(T,[(7,-12,89,.54),(7,-14,81,.54),(7,-13,71,.54),(8,-12,64,.54)],black,7)
 for j in (-1,1):
  disc(K,12+j*4.3,-13.4,53,.54,steel,1,8)
  disc(T,17+j*3,-13.6+1.6*j,79,.46,steel,1,8)
s=1
tube(p,[(0,-2,97,17,13),(0,-2,98,18,14),(0,-2,105,18,14),(0,-2,106,17,13)],black,18)
box(p,0,-17,101,11,7,3,iron);box(p,0,-17.5,101,9,5,1,black);box(p,0,-18,101,5,3,1,steel)
box(d,0,-19.5,134,6,10,6,black);box(d,0,-20,134,4.7,8,2,iron)
for j in range(4):box(d,0,-20.4,132+j*1.5,3,.72,1,dim if j==3 else black)
box(d,-9,-20,133,4,1,3,ice)
box(d,0,10,133,29,32,12,rub,2)
box(d,0,20,134,21,26,4,navy,1.5)
for j in range(5):box(d,0,23,130+j*2,15,1.2,2,black)
box(d,-15,9,141,5,21,8,iron)
line(d,[(-15,13,148,1.5),(-15,13,155,1),(-15,13,156,.46),(-16,14,171,.32)],black,8)
line(d,[(-16,14,170,.39),(-16,14,171,.39)],ice,8)
for j in range(3):box(d,9+j*2.7,-19,122,2.4,7,5,black)

line(c,[(-16,-10,125,1.15),(-18,-12,120,1.15),(-17,-15,114,1.15),(-14,-17,111,1.15),(-10,-18,111,1.15),(-7,-18,114,1.15),(-7,-17,118,1.15)],black,10)
disc(c,-7,-19,118,2.4,iron,4);disc(c,-7,-19.5,118,1.6,rub);disc(c,-7,-19.8,118,.72,dim)
for j in range(6):box(d,0,-13.6,149+j*.95,4.7,.7,2,black)

tube(b,[(0,-4,102,15,11,rub,a),(0,-4,106,16,12),(0,-4,112,16.3,12),(0,-4,120,16,12,rub,c)],rub,18)
for j in range(3):box(b,0,-16.3,106+j,16,.72,2,black)

m=bpy.data.meshes.new('Vesper')
m.from_pydata(verts,[],faces);m.update()
for poly in m.polygons:poly.use_smooth=True
m.use_auto_smooth=True;m.auto_smooth_angle=math.radians(39)
o=bpy.data.objects.new('SKM_RangedVesper',m);sc.collection.objects.link(o)
col=m.color_attributes.new(name='Surface',type='BYTE_COLOR',domain='POINT')
for i,C in enumerate(colors):col.data[i].color=C
for name,items in groups.items():
 assert name in B,name
 g=o.vertex_groups.new(name=name)
 for i,w in items:g.add([i],w,'REPLACE')
o.parent=rig;o.modifiers.new('Manny','ARMATURE').object=rig
mat=bpy.data.materials.new('M_Vesper');mat.use_nodes=True;m.materials.append(mat)
nodes=mat.node_tree.nodes;link=mat.node_tree.links.new
shader=nodes.get('Principled BSDF')
attr=nodes.new('ShaderNodeVertexColor');attr.layer_name='Surface';attr.location=(-600,60)
mul=nodes.new('ShaderNodeMath');mul.operation='MULTIPLY';mul.inputs[1].default_value=3;mul.location=(-340,-220)
link(attr.outputs[0],shader.inputs['Base Color']);link(attr.outputs[0],shader.inputs['Emission Color'])
sep=nodes.new('ShaderNodeSeparateColor');sep.location=(-430,-500)
gate=nodes.new('ShaderNodeMath');gate.operation='GREATER_THAN';gate.inputs[1].default_value=.55;gate.location=(-210,-500)
link(attr.outputs[0],sep.inputs[0]);link(sep.outputs[2],gate.inputs[0]);link(gate.outputs[0],mul.inputs[0])
link(attr.outputs[1],shader.inputs['Roughness']);link(mul.outputs[0],shader.inputs['Emission Strength'])
shader.inputs['Roughness'].default_value=.47
bpy.ops.object.select_all(action='DESELECT');o.select_set(True);rig.select_set(True);bpy.context.view_layer.objects.active=o
print('stats',len(verts),sum(len(f)-2 for f in faces),len(groups),[b.name for b in rig.data.bones if not b.parent])
bpy.ops.export_scene.fbx(filepath=str(out/'SKM_RangedVesper.fbx'),use_selection=True,object_types={'ARMATURE','MESH'},add_leaf_bones=False,bake_anim=False,apply_unit_scale=True,use_armature_deform_only=False,axis_forward='-Y',axis_up='Z',colors_type='SRGB')
sc.world=bpy.data.worlds.new('Dusk');sc.world.color=(.036,.046,.078)
def aim(obj,pt=(0,0,92)):obj.rotation_euler=(V(pt)-obj.location).to_track_quat('-Z','Y').to_euler()
for pos,power,tint in [((-170,-240,300),1400000,(.93,.97,1)),((80,120,240),2150000,(.46,.65,1)),((-140,70,120),1600000,(.19,.62,1)),((160,-165,125),540000,(.52,.62,1))]:
 bpy.ops.object.light_add(type='AREA',location=pos);lamp=bpy.context.object;lamp.data.energy=power;lamp.data.color=tint;lamp.data.shape='DISK';lamp.data.size=125;aim(lamp)
bpy.ops.object.camera_add(location=(145,-485,139));cam=sc.camera=bpy.context.object;cam.data.lens=83;aim(cam)
sc.render.engine='CYCLES';sc.cycles.samples=10;sc.cycles.use_denoising=True
sc.render.resolution_x=900;sc.render.resolution_y=1200;sc.render.resolution_percentage=100
sc.render.filepath=str(out/'Vesper.png')
sc.use_nodes=True;nt=sc.node_tree;gl=nt.nodes.new('CompositorNodeGlare');gl.glare_type='FOG_GLOW';gl.size=7
nt.links.new(nt.nodes.get('Render Layers').outputs[0],gl.inputs[0]);nt.links.new(gl.outputs[0],nt.nodes.get('Composite').inputs[0])
bpy.ops.object.select_all(action='DESELECT');o.select_set(True);bpy.context.view_layer.objects.active=o
for area in bpy.context.screen.areas:
 if area.type=='VIEW_3D':
  space=area.spaces.active;space.overlay.show_overlays=False;space.shading.color_type='VERTEX';space.region_3d.view_distance=300;space.region_3d.view_location=(0,0,100);space.region_3d.view_rotation=cam.rotation_euler.to_quaternion()
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Vesper.blend'))
bpy.ops.render.render(write_still=True)
cam.location=(85,-225,171);aim(cam,(0,0,148));sc.render.filepath=str(out/'Detail.png')
bpy.ops.render.render(write_still=True)
