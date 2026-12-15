import bpy,math,random,numpy as np
from pathlib import Path
from mathutils import Vector as V
out=Path(__file__).resolve().parent
bpy.ops.wm.open_mainfile(filepath=str(out.parent/'Ranged/Vesper.blend'))
sc=bpy.context.scene
o=bpy.data.objects['SKM_RangedVesper'];o.name='SKM_RangedVesperPBR'
rig=o.parent;m=o.data;mat=m.materials[0];mat.name='M_VesperPBR'
bpy.ops.object.select_all(action='DESELECT');o.select_set(True);bpy.context.view_layer.objects.active=o
m.uv_layers.new(name='SurfaceUV')
bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.smart_project(angle_limit=1.12,island_margin=.0012,margin_method='ADD',scale_to_bounds=True)
bpy.ops.object.mode_set(mode='OBJECT')
print('unwrap done',flush=True)
m.calc_loop_triangles()
(out.parents[1]/'Saved/CodexAnalysis').mkdir(parents=True,exist_ok=True)
N=4096
uv=np.array([v.uv[:] for v in m.uv_layers.active.data],np.float32)*N-.5
rgba=np.array([c.color[:] for c in m.color_attributes['Surface'].data],np.float32)
R=np.zeros((N,N),np.float32);edge=np.zeros_like(R)
norms={}
for poly in m.polygons:
 for key in poly.edge_keys:norms.setdefault(key,[]).append(poly.normal.copy())
sharp={key for key,ns in norms.items() if len(ns)==2 and ns[0].dot(ns[1])<.845}
for tri in m.loop_triangles:
 q=uv[list(tri.loops)];a,b,c=q
 x,y=np.maximum(0,np.ceil(q.min(0)).astype(int))
 X,Y=np.minimum(N,np.floor(q.max(0)).astype(int)+1)
 if X<=x or Y<=y:continue
 det=(b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1])
 if abs(det)<.001:continue
 i=np.arange(x,X,dtype=np.float32)-a[0];j=np.arange(y,Y,dtype=np.float32)[:,None]-a[1]
 v=(i*(c[1]-a[1])-j*(c[0]-a[0]))/det
 w=(j*(b[0]-a[0])-i*(b[1]-a[1]))/det
 u=1-v-w;inside=(u>=-.0001)&(v>=-.0001)&(w>=-.0001)
 ids=list(tri.vertices)
 rr=rgba[ids,3]
 R[y:Y,x:X][inside]=(u*rr[0]+v*rr[1]+w*rr[2])[inside]
 for l,weight in enumerate((u,v,w)):
  if tuple(sorted((ids[l-2],ids[l-1]))) in sharp:
   scale=abs(det)/max(.001,np.linalg.norm(q[l-2]-q[l-1]))
   reg=edge[y:Y,x:X]
   np.maximum(reg,1-weight*scale/3.5,out=reg,where=inside)
print('atlas',np.mean(R>0),flush=True)
np.savez(out.parents[1]/'Saved/CodexAnalysis/VesperUV.npz',R=R,edge=edge)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out.parents[1]/'Saved/CodexAnalysis/VesperUV.blend'))
import bpy,math,random,numpy as np,zlib,struct
from pathlib import Path
from mathutils import Vector as V
out=Path(__file__).resolve().parent
cache=out.parents[1]/'Saved/CodexAnalysis'
N=4096
def png(name,rgb):
 def chunk(tag,buf):
  return struct.pack('>I',len(buf))+tag+buf+struct.pack('>I',zlib.crc32(tag+buf))
 data=b''.join(b'\0'+row.tobytes() for row in rgb[::-1])
 (out/(name+'.png')).write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>2I5B',N,N,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(data,3))+chunk(b'IEND',b''))
def textures():
 src=np.load(cache/'VesperUV.npz')
 R=src['R'];edge=src['edge']
 rng=np.random.default_rng(763)
 scratch=np.zeros_like(R)
 for i in range(16500):
  x,y=rng.uniform(0,N,2);theta=rng.uniform(0,6.283);length=int(5+rng.exponential(23))
  t=np.linspace(0,1,length*2,dtype=np.float32)
  X=x+t*length*math.cos(theta);Y=y+t*length*math.sin(theta)+t*t*rng.normal()*1.8
  power=np.sin(t*3.14159)**.5*rng.uniform(.25,1)
  for a,b in [(0,0),(1,0),(0,1),(1,1)]:
   ix=X.astype(int)+a;iy=Y.astype(int)+b
   np.maximum.at(scratch,(iy%N,ix%N),power*(1-abs(X-ix))*(1-abs(Y-iy)))
 noise={n:rng.random((N//n+2,N//n+2),dtype=np.float32) for n in (3,9,38,124)}
 maps=np.empty((N,N,6),np.uint8)
 for start in range(0,N,256):
  sl=slice(max(0,start-1),min(N,start+257));sub=slice(start-sl.start,start-sl.start+256)
  y=np.arange(sl.start,sl.stop,dtype=np.float32)[:,None];x=np.arange(N,dtype=np.float32)
  def grain(n):
   z=noise[n];i=(x/n).astype(int);j=(y/n).astype(int);u=x/n%1;v=y/n%1
   return ((1-u)*z[j,i]+u*z[j,i+1])*(1-v)+v*((1-u)*z[j+1,i]+u*z[j+1,i+1])-.5
  def sat(v):return np.clip(v,0,1)
  r=R[sl];E=edge[sl];scuff=scratch[sl];fine=rng.random(r.shape,dtype=np.float32)-.5
  g=grain(3);h=grain(9);cloud=grain(38)+grain(124)*.6
  armor=(r>.25)&(r<.47);fabric=r>.65
  weave=np.sin(x*1.52+y*.36)*np.sin(y*1.52-x*.36)*.65+np.cos(x*.94+y*1.74)*.35
  chips=sat((E*.86+g*.67+h*.64+fine*.38+cloud*.36-.52)*3.2)
  wear=sat(chips*.89+scuff*.87+sat(cloud*.085+fine*.028+g*.05))*armor+fabric*sat(.006+weave*.024+fine*.012)
  rough=sat(r+armor*(cloud*.24+g*.077+h*.11+fine*.085-wear*.14)+fabric*(weave*.12+cloud*.18)+fine*.022)
  metal=armor*sat(np.where(r<.33,.79,.19)+wear*.81)
  height=armor*(fine*.095+g*.12+h*.21-chips*.45-scuff*.63)+fabric*(weave*.31+fine*.14)+fine*.023
  dy,dx=np.gradient(height);nz=1/np.sqrt(1+dx*dx+dy*dy)
  for idx,ch in enumerate([wear,rough,metal,.5-.5*dx*nz,.5-.5*dy*nz,.5+.5*nz]):
   maps[start:start+256,:,idx]=np.rint(ch[sub]*255).astype(np.uint8)
 valid=R>0
 for i in range(5):
  old=valid.copy()
  for axis,shift in [(0,1),(0,-1),(1,1),(1,-1)]:
   yy,xx=np.nonzero(np.roll(old,shift,axis)&~valid)
   maps[yy,xx]=maps[(yy-shift*(axis==0))%N,(xx-shift*(axis==1))%N];valid[yy,xx]=True
 png('T_Vesper_WRM',maps[:,:,:3]);png('T_Vesper_N',maps[:,:,3:])
textures()
bpy.ops.wm.open_mainfile(filepath=str(cache/'VesperUV.blend'))
sc=bpy.context.scene
o=bpy.data.objects['SKM_RangedVesperPBR'];rig=o.parent;mat=o.data.materials[0]
nodes=mat.node_tree.nodes;link=mat.node_tree.links.new
shader=nodes.get('Principled BSDF');attr=next(n for n in nodes if n.type=='VERTEX_COLOR')
def node(kind,x,y):
 n=nodes.new('ShaderNode'+kind);n.location=(x,y);return n
def tex(name,y):
 img=bpy.data.images.load(str(out/(name+'.png')));img.colorspace_settings.name='Non-Color';img.pack()
 n=node('TexImage',-1250,y);n.image=img;return n.outputs[0]
split=node('SeparateColor',-900,700);link(tex('T_Vesper_WRM',700),split.inputs[0])
mix=node('MixRGB',-320,640);mix.inputs[2].default_value=(.32,.37,.43,1)
link(split.outputs[0],mix.inputs[0]);link(attr.outputs[0],mix.inputs[1]);link(mix.outputs[0],shader.inputs['Base Color'])
link(split.outputs[1],shader.inputs['Roughness']);link(split.outputs[2],shader.inputs['Metallic'])
norm=node('NormalMap',-850,-500);link(tex('T_Vesper_N',-500),norm.inputs['Color']);link(norm.outputs[0],shader.inputs['Normal'])
sc.cycles.samples=20;sc.render.resolution_percentage=100
cam=sc.camera
sc.render.filepath=str(out/'VesperPBR.png')
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'VesperPBR.blend'))
bpy.ops.object.select_all(action='DESELECT');o.select_set(True);rig.select_set(True)
bpy.ops.export_scene.fbx(filepath=str(out/'SKM_RangedVesperPBR.fbx'),use_selection=True,object_types={'ARMATURE','MESH'},add_leaf_bones=False,bake_anim=False,apply_unit_scale=True,use_armature_deform_only=False,axis_forward='-Y',axis_up='Z',colors_type='SRGB')
bpy.ops.render.render(write_still=True)
def shoot(name,P,T):
 cam.location=P;cam.rotation_euler=(V(T)-cam.location).to_track_quat('-Z','Y').to_euler()
 sc.render.filepath=str(out/(name+'.png'));bpy.ops.render.render(write_still=True)
shoot('DetailPBR',(85,-225,171),(0,0,148))
sc.render.resolution_x=1350;sc.render.resolution_y=1000
shoot('Macro',(59,-87,154),(20,-8,138))
