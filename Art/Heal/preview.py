import bpy
from pathlib import Path
out=Path(__file__).resolve().parent
bpy.ops.wm.open_mainfile(filepath=str(out/'Heal.blend'))
sc=bpy.context.scene
cache=out.parents[1]/'Saved/CodexAnalysis/HealFrames';cache.mkdir(exist_ok=True)
sc.render.resolution_percentage=85
sc.render.filepath=str(cache/'f')
bpy.ops.render.render(animation=True)

rig=next(o for o in sc.objects if o.type=='ARMATURE')
man=next(o for o in sc.objects if o.type=='MESH')
original=set(sc.objects)
bpy.ops.import_scene.fbx(filepath=str(cache.parent/'Manny.fbx'),ignore_leaf_bones=False,automatic_bone_orientation=False,use_custom_normals=False)
full=next(o for o in sc.objects if o.type=='MESH' and o not in original)
full.parent=rig
for m in full.modifiers:
 if m.type=='ARMATURE':m.object=rig
full.data.materials.clear()
full.data.materials.append(man.data.materials[0])
for p in full.data.polygons:p.material_index=0
man.hide_render=True
from mathutils import Vector
sc.camera.location=(150,-130,161)
sc.camera.rotation_euler=(Vector((0,-15,131))-sc.camera.location).to_track_quat('-Z','Y').to_euler()
sc.camera.data.lens=45
sc.render.filepath=str(cache/'s')
bpy.ops.render.render(animation=True)
editor=sc.sequence_editor_create()
seq=editor.sequences
parts=[('FPS    /    1x','f',[1]*18+list(range(1,80))+[79]*25),('FPS    /    0.5x','f',[i for i in range(1,80) for _ in range(2)]+[79]*20),('GEST    /    0.5x','s',[1]*15+[i for i in range(1,80) for _ in range(2)]+[79]*22)]
cursor=1
for title,prefix,frames in parts:
 strip=seq.new_image(title,str(cache/(prefix+'%04d.png'%frames[0])),1,cursor)
 for f in frames[1:]:strip.elements.append(prefix+'%04d.png'%f)
 label=seq.new_effect(title,'TEXT',channel=3,frame_start=cursor,frame_end=cursor+len(frames))
 label.text=title;label.font_size=26;label.location=(.032,.066);label.use_shadow=True;label.align_x='LEFT'
 cursor+=len(frames)
sc.frame_end=cursor-1;sc.frame_set(1)
sc.render.image_settings.file_format='FFMPEG';sc.render.ffmpeg.format='MPEG4';sc.render.ffmpeg.codec='H264';sc.render.ffmpeg.constant_rate_factor='HIGH'
sc.render.filepath=str(out/'Heal_FPS.mp4')
bpy.ops.render.render(animation=True)
print('VIDEO',cursor-1)




